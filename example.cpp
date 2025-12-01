#include "BackTracer.h"

#include <format>
#include <iostream>

void func2() {
    std::cout << "Enter func2()" << std::endl;

    BackTracer::Trace([](const TraceContext& ctx) {
        std::cout <<
            std::format(
                "    #{:02d}    {:010X}    {}    {}",
                ctx.depth,
                ctx.lr - (uintptr_t)ctx.info.dli_fbase,
                ctx.info.dli_fname ? (BackTracer::Trim(ctx.info.dli_fname)) : "UNKNOWN",
                ctx.info.dli_sname ? (BackTracer::Trim(ctx.info.dli_sname)) : ""
            )
        << std::endl;
    });

    BackTracer::Trace(99, true, [](const TraceContext& ctx) {
        std::cout <<
            std::format(
                "    #{:02d}    {:010X}    {}    {}",
                ctx.depth,
                ctx.lr - (uintptr_t)ctx.info.dli_fbase,
                ctx.info.dli_fname ? (BackTracer::Trim(ctx.info.dli_fname)) : "UNKNOWN",
                ctx.info.dli_sname ? (BackTracer::Trim(ctx.info.dli_sname)) : ""
            )
        << std::endl;
    });
}

void func1() {
    std::cout << "Enter func1()" << std::endl;
    func2();
}

int main() {
    func1();
    return 0;
}
