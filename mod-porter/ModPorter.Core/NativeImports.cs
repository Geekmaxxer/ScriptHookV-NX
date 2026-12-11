namespace ModPorter.Core;

internal sealed class NativeImports {
    // PC SDK namespace spellings used to look up candidates in the Switch index.
    static readonly Dictionary<string, string> PcNamespaces = new(StringComparer.Ordinal) {
        ["APP"] = "APPS", ["BRAIN"] = "BRAINS", ["CAM"] = "CAMERA",
        ["INTERIOR"] = "INTERIORS", ["ITEMSET"] = "ITEMSETS", ["PATHFIND"] = "PATH"
    };

    readonly NativeCatalog catalog;
    readonly ILookup<string, NativeEntry> byName;
    readonly IReadOnlyDictionary<string, string> aliases;
    readonly IReadOnlyDictionary<string, List<(int Position, string Path)>> includes;
    readonly IReadOnlyDictionary<string, SourceFile> files;
    readonly Dictionary<string, (HashSet<string> Namespaces, List<string> Includes)> headerDirectives = new(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string, HashSet<string>> headerImports = new(StringComparer.OrdinalIgnoreCase);

    public NativeImports(NativeCatalog catalog, IReadOnlyDictionary<string, string> aliases,
                         IReadOnlyDictionary<string, List<(int Position, string Path)>> includes,
                         IReadOnlyDictionary<string, SourceFile> files) {
        this.catalog = catalog;
        this.aliases = aliases;
        this.includes = includes;
        this.files = files;
        byName = catalog.Entries.Values.ToLookup(entry => entry.Name.Split("::")[1], StringComparer.Ordinal);
    }

    string? ReadNamespace(List<Token> source, int at) {
        if (at + 3 >= source.Count || source[at].Text != "using" || source[at + 1].Text != "namespace") return null;
        int nameAt = source[at + 2].Text == "::" ? at + 3 : at + 2;
        if (nameAt + 1 >= source.Count || source[nameAt + 1].Text != ";") return null;
        string name = source[nameAt].Text;
        name = aliases.GetValueOrDefault(name, PcNamespaces.GetValueOrDefault(name, name));
        return catalog.Namespaces.Contains(name) ? name : null;
    }

    (HashSet<string> Namespaces, List<string> Includes) ReadHeader(string path) {
        if (headerDirectives.TryGetValue(path, out var cached)) return cached;
        var namespaces = new HashSet<string>(StringComparer.Ordinal);
        var exportedIncludes = new List<string>();
        var source = CppLexer.Tokens(files[path].Text);
        var localIncludes = includes[path];
        int depth = 0, nextInclude = 0;
        for (int i = 0; i < source.Count; i++) {
            while (nextInclude < localIncludes.Count && localIncludes[nextInclude].Position <= source[i].Start) {
                if (depth == 0) exportedIncludes.Add(localIncludes[nextInclude].Path);
                nextInclude++;
            }
            if (source[i].Text == "{") depth++;
            else if (source[i].Text == "}") depth--;
            else if (depth == 0 && ReadNamespace(source, i) is string ns) namespaces.Add(ns);
        }
        if (depth == 0) {
            for (; nextInclude < localIncludes.Count; nextInclude++)
                exportedIncludes.Add(localIncludes[nextInclude].Path);
        }
        return headerDirectives[path] = (namespaces, exportedIncludes);
    }

    HashSet<string> FromHeader(string path) {
        if (headerImports.TryGetValue(path, out var cached)) return cached;
        var result = new HashSet<string>(StringComparer.Ordinal);
        var visited = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var pending = new Stack<string>();
        pending.Push(path);
        while (pending.TryPop(out string? current)) {
            if (!visited.Add(current) || !includes.ContainsKey(current)) continue;
            var header = ReadHeader(current);
            result.UnionWith(header.Namespaces);
            foreach (string child in header.Includes) pending.Push(child);
        }
        headerImports[path] = result;
        return result;
    }

    public IEnumerable<(Token At, NativeEntry Candidate)> Find(string path, List<Token> source) {
        var scopes = new List<HashSet<string>?> { null };
        var localIncludes = includes[path];
        int nextInclude = 0;
        for (int i = 0; i < source.Count; i++) {
            var token = source[i];
            while (nextInclude < localIncludes.Count && localIncludes[nextInclude].Position <= token.Start) {
                var inherited = FromHeader(localIncludes[nextInclude].Path);
                if (inherited.Count > 0) (scopes[^1] ??= new(StringComparer.Ordinal)).UnionWith(inherited);
                nextInclude++;
            }
            if (token.Text == "{") {
                scopes.Add(null);
            } else if (token.Text == "}" && scopes.Count > 1) {
                scopes.RemoveAt(scopes.Count - 1);
            } else if (ReadNamespace(source, i) is string ns) {
                (scopes[^1] ??= new(StringComparer.Ordinal)).Add(ns);
            } else if (i + 1 < source.Count && source[i + 1].Text == "(" &&
                       (i == 0 || source[i - 1].Text is not ("::" or "." or "->" or "~"))) {
                foreach (var entry in byName[token.Text]) {
                    string candidateNamespace = entry.Name[..entry.Name.IndexOf("::", StringComparison.Ordinal)];
                    if (scopes.Any(scope => scope?.Contains(candidateNamespace) == true)) yield return (token, entry);
                }
            }
        }
    }
}
