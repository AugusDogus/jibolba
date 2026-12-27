// Counts and prints the calls of the stubs in null_*.cpp.
#include "null_call.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

bool gPrintNullCalls;
static NullCall* sCalled;

NullArgument::NullArgument(int value) { snprintf(text, sizeof(text), "%d", value); }
NullArgument::NullArgument(unsigned value) { snprintf(text, sizeof(text), value < 0x10000 ? "%u" : "0x%X", value); }
NullArgument::NullArgument(double value) { snprintf(text, sizeof(text), "%g", value); }
NullArgument::NullArgument(const void* value) { snprintf(text, sizeof(text), value ? "pointer" : "null"); }
NullArgument::NullArgument(const char* value) { if (value) snprintf(text, sizeof(text), "\"%s\"", value); else snprintf(text, sizeof(text), "null"); }
NullArgument::NullArgument(Color value) { snprintf(text, sizeof(text), "#%02X%02X%02X%02X", value.r, value.g, value.b, value.a); }

void NullCall__First(NullCall* call, int count, const NullArgument* arguments)
{
    call->next = sCalled;
    sCalled = call;
    static const char* const environment = getenv("JIBOLBA_PRINT_STUBS");
    if (!gPrintNullCalls && !(environment && environment[0] == '1')) return;
    std::string line = std::string("stub: ") + call->name + "(";
    for (int i = 0; i < count; i++) line += (i ? ", " : "") + std::string(arguments[i].text);
    fprintf(stderr, "%s)\n", line.c_str());
}

void NullFunctions__Report()
{
    std::vector<const NullCall*> called;
    for (const NullCall* c = sCalled; c; c = c->next) called.push_back(c);
    std::sort(called.begin(), called.end(), [](const NullCall* a, const NullCall* b) { return strcmp(a->name, b->name) < 0; });
    printf("functions without a body that were called:");
    for (const NullCall* c : called) printf(" %s %lld", c->name, c->calls);
    printf("\n");
}
