# sh montar.sh [saida.exe]   (na pasta do código, com o w64devkit no PATH)
saida=${1:-ExpeditionOverlay.exe}
arte=arte; [ -d arte ] || arte=../arte
t=$(mktemp -d) || exit 1; op="-O2 -ffast-math -Wall -Wextra"
windres -I $arte ExpeditionOverlay.rc -O coff -o $t/r.o || exit 1
gcc $op -DWinMain=abrir_hoje -Ihoje -I. -c ExpeditionOverlay.c -o $t/h.o & a=$!
gcc $op -funroll-loops -DWinMain=abrir_avx2 -DVIGIA -mavx2 -mfma -mbmi -mbmi2 -Iavx2 -I. -c ExpeditionOverlay.c -o $t/v.o & b=$!
wait $a && wait $b || exit 1
gcc -O2 -Wall -Wextra -c principal.c -o $t/p.o && gcc -s -static -mwindows -Wl,--stack,16777216 -o "$saida" $t/p.o $t/h.o $t/v.o $t/r.o -lwinhttp -lgdi32 -luser32 -lshell32 -lbcrypt -ld3d11 -ldxgi -ldxguid && ls -l "$saida"
e=$?; rm -f $t/*.o; rmdir $t; exit $e
