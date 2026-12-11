#include "script.h"

unsigned sequence;

namespace {
struct Early {
    Early() { sequence = 1; }
    ~Early() { sequence = sequence * 10 + 4; }
};
Early early __attribute__((init_priority(200)));
}
