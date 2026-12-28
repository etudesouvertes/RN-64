// この PC の CPU が AVX2 を使えるかを、ほかのどのコードよりも先に調べる。
// 音源は AVX2 で組むので、使えない CPU ではそのままだと何も言わずに落ちる (DAW ごと落ちることもある)。
// このファイルは AVX2 なしで組む (CMakeLists.txt。VST3・Standalone の側に入れる)。
//
// CRT の C の初期化 (.CRT$XI) は C++ の大域変数の初期化より先に動き、0 以外を返すと
// DLL は読み込みに失敗し (DAW は使えないプラグインとして扱う)、EXE はそこで終わる。
#ifdef _WIN32
#ifdef __AVX2__
#error CpuCheck.cpp must be built without /arch:AVX2
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <immintrin.h>
#include <intrin.h>

namespace {

bool cpuOk()
{
#ifdef RN64_CPUCHECK_FAIL  // 試験用: 使えない CPU のふりをする
    return false;
#else
    int r[4];
    __cpuid(r, 0);
    if (r[0] < 7) return false;
    __cpuid(r, 1);
    const bool fma = (r[2] >> 12) & 1, osxsave = (r[2] >> 27) & 1, avx = (r[2] >> 28) & 1;
    if (!fma || !osxsave || !avx) return false;
    if ((_xgetbv(0) & 6) != 6) return false;  // OS が YMM の状態を保存するか
    __cpuidex(r, 7, 0);
    const bool bmi1 = (r[1] >> 3) & 1, avx2 = (r[1] >> 5) & 1, bmi2 = (r[1] >> 8) & 1;
    return bmi1 && avx2 && bmi2;
#endif
}

int __cdecl checkCpu()
{
    if (cpuOk()) return 0;
#ifdef RN64_CPUCHECK_DIALOG  // Standalone だけ。DLL の読み込みの途中で窓を出すと止まることがある
    MessageBoxW(nullptr, L"RN-64 needs a CPU with AVX2, which this computer does not have.\n\nRN-64 には AVX2 に対応した CPU が必要です。このパソコンの CPU は対応していません。",
                L"RN-64", MB_OK | MB_ICONERROR);
#endif
    return 1;
}

}  // namespace

#pragma section(".CRT$XIU", long, read)
extern "C" __declspec(allocate(".CRT$XIU")) int(__cdecl* const rn64CpuCheck)() = checkCpu;
#pragma comment(linker, "/include:rn64CpuCheck")
#endif
