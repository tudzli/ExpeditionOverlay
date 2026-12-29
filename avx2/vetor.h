// Oito pontos por vez. Com AVX2 é uma instrução; sem, são duas de SSE2 (todo PC de 64 bits tem).
// Regra: o vetor só DESCARTA com folga; o que sobra passa pela conta antiga, então o resultado é o mesmo.
#ifndef VETOR_H
#define VETOR_H
#include <immintrin.h>
#include <string.h>
typedef int vi __attribute__((vector_size(32))); typedef float vf __attribute__((vector_size(32)));
#ifdef __AVX2__
static inline vi v_mul(vi a, vi b) { return (vi)_mm256_madd_epi16((__m256i)a, (__m256i)b); } // valores de 16 bits
static inline int v_bits(vi a) { return _mm256_movemask_ps((__m256)a); }
static inline vf v_raiz(vf a) { return (vf)_mm256_sqrt_ps((__m256)a); }
static inline vf v_f(vi a) { return (vf)_mm256_cvtepi32_ps((__m256i)a); }
#else
typedef union { vi v; vf f; __m128i i[2]; __m128 s[2]; } v_u;
static inline vi v_mul(vi a, vi b) { v_u x = {.v = a}, y = {.v = b}, r; r.i[0] = _mm_madd_epi16(x.i[0], y.i[0]); r.i[1] = _mm_madd_epi16(x.i[1], y.i[1]); return r.v; }
static inline int v_bits(vi a) { v_u x = {.v = a}; return _mm_movemask_ps(x.s[0]) | _mm_movemask_ps(x.s[1]) << 4; }
static inline vf v_raiz(vf a) { v_u x = {.f = a}, r; r.s[0] = _mm_sqrt_ps(x.s[0]); r.s[1] = _mm_sqrt_ps(x.s[1]); return r.f; }
static inline vf v_f(vi a) { v_u x = {.v = a}, r; r.s[0] = _mm_cvtepi32_ps(x.i[0]); r.s[1] = _mm_cvtepi32_ps(x.i[1]); return r.f; }
#endif
static inline vi v_ler(const void *p) { vi v; memcpy(&v, p, 32); return v; }
static inline vi v_abs(vi a) { vi s = a >> 31; return (a ^ s) - s; }
#define V_B(v) ((v) & 255)
#define V_G(v) (((v) >> 8) & 255)
#define V_R(v) (((v) >> 16) & 255)
static inline vi v_luz(vi p) { return V_B(p) + V_G(p) + V_R(p); }
#endif
