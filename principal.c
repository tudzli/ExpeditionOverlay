// O programa inteiro vai duas vezes no exe: como é hoje (qualquer PC de 64 bits) e para AVX2. Aqui só escolhe qual abrir.
#include <windows.h>
int WINAPI abrir_hoje(HINSTANCE, HINSTANCE, LPSTR, int); int WINAPI abrir_avx2(HINSTANCE, HINSTANCE, LPSTR, int);
int WINAPI WinMain(HINSTANCE i, HINSTANCE a, LPSTR c, int m) {
    __builtin_cpu_init(); // já confere também se o Windows guarda os registros de 256 bits
    return (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") && __builtin_cpu_supports("bmi") && __builtin_cpu_supports("bmi2") ? abrir_avx2 : abrir_hoje)(i, a, c, m);
}
