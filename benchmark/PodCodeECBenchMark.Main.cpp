/***************************************************************************************************************************************************************
 * @file    PodCodeECBenchMark.Main.cpp 2026-12-13 20:04:40
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
int main(const int argc, char** argv)
{
    // 必须放在最开始！如果成功禁用 ASLR，程序会从这里重新启动
    benchmark::MaybeReenterWithoutASLR(argc, argv);

    std::vector<char*> args(argv, argv + argc);

    // 2. 强制追加表格化参数
    const std::string tabular_arg = "--benchmark_counters_tabular=true";
    args.push_back(const_cast<char*>(tabular_arg.c_str()));

    // 3. 更新 argc 的数量
    int fake_argc = static_cast<int>(args.size());

    // 4. 初始化和运行 benchmark
    ::benchmark::Initialize(&fake_argc, args.data());
    if (::benchmark::ReportUnrecognizedArguments(fake_argc, args.data()))
    {
        return 1;
    }
    ::benchmark::RunSpecifiedBenchmarks();
    ::benchmark::Shutdown();

    return 0;
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
