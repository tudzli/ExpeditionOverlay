# sh montar.sh [saida.exe]   (na pasta do código, com o w64devkit no PATH)
saida=${1:-ExpeditionOverlay.exe}
arte=arte; [ -d arte ] || arte=../arte
t=$(mktemp -d) || exit 1; op="-g -O2 -ffast-math -Wall -Wextra"
trap 'e=$?; wait; rm -rf "$t"; exit $e' EXIT # também quando falha: espera o outro gcc e apaga os temporários
windres -I $arte ExpeditionOverlay.rc -O coff -o $t/r.o || exit 1
gcc $op -DWinMain=abrir_hoje -I. -c ExpeditionOverlay.c -o $t/h.o & a=$!
gcc $op -funroll-loops -DWinMain=abrir_avx2 -DVIGIA -mavx2 -mfma -mbmi -mbmi2 -I. -c ExpeditionOverlay.c -o $t/v.o & b=$!
wait $a && wait $b || exit 1
gcc -g -O2 -Wall -Wextra -c principal.c -o $t/p.o && gcc -static -mwindows -Wl,--stack,16777216 -o "$saida" $t/p.o $t/h.o $t/v.o $t/r.o -lwinhttp -lwevtapi -lgdi32 -luser32 -lshell32 -lbcrypt -ld3d11 -ldxgi -ldxguid && nm -n "$saida" > "${saida%.exe}.sym" && objcopy --only-keep-debug "$saida" "${saida%.exe}.debug" && strip -s "$saida" && ls -l "$saida"
