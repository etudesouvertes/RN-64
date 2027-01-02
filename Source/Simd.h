// 音源の計算で使う、float 8 個 (F8) と double 4 個 (D4) のまとめ計算。
//   AVX2 (Windows):        __m256・__m256d をそのまま使う
//   NEON (Apple シリコン): 128 ビットを 2 つ並べる。積和は 1 回の丸め (FMA) なので、AVX2 と同じ答えになる
//   SSE4.1 (Intel の Mac): 同じく 2 つ並べる。積和は 2 回丸める。AVX2 の 1.7 倍ほど重いが、AVX2 のない Mac と、古い macOS の
//                          Rosetta でも動く。Windows でも RN64_SIMD_SSE を付けると、この形で組める (試験用)
#pragma once
#if defined(__aarch64__) || defined(_M_ARM64)
#define RN64_SIMD_NEON 1
#include <arm_neon.h>
#else
#include <immintrin.h>
#if defined(__APPLE__) && ! defined(RN64_SIMD_SSE)
#define RN64_SIMD_SSE 1
#endif
#if ! defined(RN64_SIMD_SSE) && ! defined(__AVX2__)
#error Build RN-64 with /arch:AVX2
#endif
#endif

namespace rn64 {

#if ! defined(RN64_SIMD_NEON) && ! defined(RN64_SIMD_SSE)
using F8 = __m256;
using D4 = __m256d;

inline F8 vLoad (const float* p)        { return _mm256_load_ps (p); }   // 32 バイト境界
inline void vStore (float* p, F8 a)     { _mm256_store_ps (p, a); }
inline F8 vSet (float x)                { return _mm256_set1_ps (x); }
inline F8 vAdd (F8 a, F8 b)             { return _mm256_add_ps (a, b); }
inline F8 vSub (F8 a, F8 b)             { return _mm256_sub_ps (a, b); }
inline F8 vMul (F8 a, F8 b)             { return _mm256_mul_ps (a, b); }
inline F8 vFma (F8 a, F8 b, F8 c)       { return _mm256_fmadd_ps (a, b, c); }   // a b + c
inline F8 vFnma (F8 a, F8 b, F8 c)      { return _mm256_fnmadd_ps (a, b, c); }  // c - a b
inline F8 vSqrt (F8 a)                  { return _mm256_sqrt_ps (a); }
inline F8 vAbs (F8 a)                   { return _mm256_andnot_ps (_mm256_set1_ps (-0.0f), a); }
inline float vSum (F8 x)
{
    const __m128 a = _mm_add_ps (_mm256_castps256_ps128 (x), _mm256_extractf128_ps (x, 1));
    const __m128 b = _mm_add_ps (a, _mm_movehl_ps (a, a));
    return _mm_cvtss_f32 (_mm_add_ss (b, _mm_shuffle_ps (b, b, 1)));
}

inline D4 vLoad (const double* p)       { return _mm256_loadu_pd (p); }  // 境界は問わない
inline void vStore (double* p, D4 a)    { _mm256_store_pd (p, a); }      // 32 バイト境界
inline D4 vWiden (const float* p)       { return _mm256_cvtps_pd (_mm_load_ps (p)); }  // float 4 個 (16 バイト境界) を double に
inline D4 vSet (double x)               { return _mm256_set1_pd (x); }
inline D4 vAdd (D4 a, D4 b)             { return _mm256_add_pd (a, b); }
inline D4 vSub (D4 a, D4 b)             { return _mm256_sub_pd (a, b); }
inline D4 vMul (D4 a, D4 b)             { return _mm256_mul_pd (a, b); }
inline D4 vDiv (D4 a, D4 b)             { return _mm256_div_pd (a, b); }
inline D4 vFma (D4 a, D4 b, D4 c)       { return _mm256_fmadd_pd (a, b, c); }
inline D4 vFnma (D4 a, D4 b, D4 c)      { return _mm256_fnmadd_pd (a, b, c); }
inline D4 vRound (D4 a)                 { return _mm256_round_pd (a, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC); }
inline D4 vPow2 (D4 n)  // 2 の n 乗。n は整数の値で、|n| < 1023
{
    return _mm256_castsi256_pd (_mm256_slli_epi64 (_mm256_add_epi64 (_mm256_cvtepi32_epi64 (_mm256_cvtpd_epi32 (n)), _mm256_set1_epi64x (1023)), 52));
}
inline double vSum (D4 x)
{
    const __m128d a = _mm_add_pd (_mm256_castpd256_pd128 (x), _mm256_extractf128_pd (x, 1));
    return _mm_cvtsd_f64 (_mm_add_sd (a, _mm_unpackhi_pd (a, a)));
}

#else
namespace half {  // 128 ビットの 1 つ分
#ifdef RN64_SIMD_NEON
using F = float32x4_t;
using D = float64x2_t;
inline F load (const float* p)          { return vld1q_f32 (p); }
inline void store (float* p, F a)       { vst1q_f32 (p, a); }
inline F set (float x)                  { return vdupq_n_f32 (x); }
inline F add (F a, F b)                 { return vaddq_f32 (a, b); }
inline F sub (F a, F b)                 { return vsubq_f32 (a, b); }
inline F mul (F a, F b)                 { return vmulq_f32 (a, b); }
inline F fma (F a, F b, F c)            { return vfmaq_f32 (c, a, b); }
inline F fnma (F a, F b, F c)           { return vfmsq_f32 (c, a, b); }
inline F sqrt (F a)                     { return vsqrtq_f32 (a); }
inline F abs (F a)                      { return vabsq_f32 (a); }
inline float sum (F a)                  { const auto b = vadd_f32 (vget_low_f32 (a), vget_high_f32 (a)); return vget_lane_f32 (b, 0) + vget_lane_f32 (b, 1); }
inline D load (const double* p)         { return vld1q_f64 (p); }
inline void store (double* p, D a)      { vst1q_f64 (p, a); }
inline D widen (const float* p)         { return vcvt_f64_f32 (vld1_f32 (p)); }
inline D set (double x)                 { return vdupq_n_f64 (x); }
inline D add (D a, D b)                 { return vaddq_f64 (a, b); }
inline D sub (D a, D b)                 { return vsubq_f64 (a, b); }
inline D mul (D a, D b)                 { return vmulq_f64 (a, b); }
inline D div (D a, D b)                 { return vdivq_f64 (a, b); }
inline D fma (D a, D b, D c)            { return vfmaq_f64 (c, a, b); }
inline D fnma (D a, D b, D c)           { return vfmsq_f64 (c, a, b); }
inline D round (D a)                    { return vrndnq_f64 (a); }
inline D pow2 (D n)                     { return vreinterpretq_f64_s64 (vshlq_n_s64 (vaddq_s64 (vcvtq_s64_f64 (n), vdupq_n_s64 (1023)), 52)); }
inline double sum (D a)                 { return vgetq_lane_f64 (a, 0) + vgetq_lane_f64 (a, 1); }
#else
using F = __m128;
using D = __m128d;
inline F load (const float* p)          { return _mm_load_ps (p); }
inline void store (float* p, F a)       { _mm_store_ps (p, a); }
inline F set (float x)                  { return _mm_set1_ps (x); }
inline F add (F a, F b)                 { return _mm_add_ps (a, b); }
inline F sub (F a, F b)                 { return _mm_sub_ps (a, b); }
inline F mul (F a, F b)                 { return _mm_mul_ps (a, b); }
inline F fma (F a, F b, F c)            { return _mm_add_ps (_mm_mul_ps (a, b), c); }
inline F fnma (F a, F b, F c)           { return _mm_sub_ps (c, _mm_mul_ps (a, b)); }
inline F sqrt (F a)                     { return _mm_sqrt_ps (a); }
inline F abs (F a)                      { return _mm_andnot_ps (_mm_set1_ps (-0.0f), a); }
inline float sum (F a)                  { const F b = _mm_add_ps (a, _mm_movehl_ps (a, a)); return _mm_cvtss_f32 (_mm_add_ss (b, _mm_shuffle_ps (b, b, 1))); }
inline D load (const double* p)         { return _mm_loadu_pd (p); }
inline void store (double* p, D a)      { _mm_store_pd (p, a); }
inline D widen (const float* p)         { return _mm_set_pd (p[1], p[0]); }
inline D set (double x)                 { return _mm_set1_pd (x); }
inline D add (D a, D b)                 { return _mm_add_pd (a, b); }
inline D sub (D a, D b)                 { return _mm_sub_pd (a, b); }
inline D mul (D a, D b)                 { return _mm_mul_pd (a, b); }
inline D div (D a, D b)                 { return _mm_div_pd (a, b); }
inline D fma (D a, D b, D c)            { return _mm_add_pd (_mm_mul_pd (a, b), c); }
inline D fnma (D a, D b, D c)           { return _mm_sub_pd (c, _mm_mul_pd (a, b)); }
inline D round (D a)                    { return _mm_round_pd (a, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC); }
inline D pow2 (D n)                     { return _mm_castsi128_pd (_mm_slli_epi64 (_mm_add_epi64 (_mm_cvtepi32_epi64 (_mm_cvtpd_epi32 (n)), _mm_set1_epi64x (1023)), 52)); }
inline double sum (D a)                 { return _mm_cvtsd_f64 (_mm_add_sd (a, _mm_unpackhi_pd (a, a))); }
#endif
}  // namespace half

struct F8 { half::F a, b; };
struct D4 { half::D a, b; };

inline F8 vLoad (const float* p)        { return { half::load (p), half::load (p + 4) }; }
inline void vStore (float* p, F8 x)     { half::store (p, x.a); half::store (p + 4, x.b); }
inline F8 vSet (float x)                { const auto y = half::set (x); return { y, y }; }
inline F8 vAdd (F8 x, F8 y)             { return { half::add (x.a, y.a), half::add (x.b, y.b) }; }
inline F8 vSub (F8 x, F8 y)             { return { half::sub (x.a, y.a), half::sub (x.b, y.b) }; }
inline F8 vMul (F8 x, F8 y)             { return { half::mul (x.a, y.a), half::mul (x.b, y.b) }; }
inline F8 vFma (F8 x, F8 y, F8 z)       { return { half::fma (x.a, y.a, z.a), half::fma (x.b, y.b, z.b) }; }
inline F8 vFnma (F8 x, F8 y, F8 z)      { return { half::fnma (x.a, y.a, z.a), half::fnma (x.b, y.b, z.b) }; }
inline F8 vSqrt (F8 x)                  { return { half::sqrt (x.a), half::sqrt (x.b) }; }
inline F8 vAbs (F8 x)                   { return { half::abs (x.a), half::abs (x.b) }; }
inline float vSum (F8 x)                { return half::sum (half::add (x.a, x.b)); }

inline D4 vLoad (const double* p)       { return { half::load (p), half::load (p + 2) }; }
inline void vStore (double* p, D4 x)    { half::store (p, x.a); half::store (p + 2, x.b); }
inline D4 vWiden (const float* p)       { return { half::widen (p), half::widen (p + 2) }; }
inline D4 vSet (double x)               { const auto y = half::set (x); return { y, y }; }
inline D4 vAdd (D4 x, D4 y)             { return { half::add (x.a, y.a), half::add (x.b, y.b) }; }
inline D4 vSub (D4 x, D4 y)             { return { half::sub (x.a, y.a), half::sub (x.b, y.b) }; }
inline D4 vMul (D4 x, D4 y)             { return { half::mul (x.a, y.a), half::mul (x.b, y.b) }; }
inline D4 vDiv (D4 x, D4 y)             { return { half::div (x.a, y.a), half::div (x.b, y.b) }; }
inline D4 vFma (D4 x, D4 y, D4 z)       { return { half::fma (x.a, y.a, z.a), half::fma (x.b, y.b, z.b) }; }
inline D4 vFnma (D4 x, D4 y, D4 z)      { return { half::fnma (x.a, y.a, z.a), half::fnma (x.b, y.b, z.b) }; }
inline D4 vRound (D4 x)                 { return { half::round (x.a), half::round (x.b) }; }
inline D4 vPow2 (D4 x)                  { return { half::pow2 (x.a), half::pow2 (x.b) }; }
inline double vSum (D4 x)               { return half::sum (half::add (x.a, x.b)); }
#endif

}  // namespace rn64
