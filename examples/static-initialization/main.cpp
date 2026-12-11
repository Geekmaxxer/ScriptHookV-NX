#include "script.h"

extern unsigned sequence;

namespace {
struct Later {
    unsigned* value;

    Later() : value(static_cast<unsigned*>(scriptAllocate(sizeof(unsigned), alignof(unsigned), 0))) {
        sequence = sequence * 10 + 2;
        if (value) *value = 2699;
    }

    ~Later() {
        if (value) scriptFree(value);
        sequence = sequence * 10 + 3;
    }
};
Later later;

struct RollbackMarker {
    RollbackMarker() = default;
    ~RollbackMarker() {
        if (sequence == 1234) scriptSaveFile("rollback.txt", "pass\n", 5);
    }
};
RollbackMarker marker __attribute__((init_priority(150)));

bool Initialize() {
    char reject[1];
    size_t read = 0;
    if (scriptReadFile("reject.txt", reject, sizeof(reject), &read) && read && reject[0] == '1') return false;
    return sequence == 12 && later.value && *later.value == 2699;
}

void Run() {
    struct Local {
        unsigned runs;
        Local() : runs(0) { sequence = sequence * 10 + 5; }
        ~Local() { sequence = 0; }
    };
    static Local local;
    WAIT(0);
    const char* result = ++local.runs == 1 ? "first.txt" : "restart.txt";
    const bool ok = sequence == 125 && later.value && *later.value == 2699;
    scriptSaveFile(result, ok ? "pass\n" : "fail\n", 5);
}
}

SHV_NX_PLUGIN_WITH_INIT("static-initialization", Run, Initialize)
