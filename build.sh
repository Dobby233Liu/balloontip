windres -c 65001 -DUNICODE -o resources.o resources.rc
gcc -mwindows -municode -m32 -march=i486 -O3 -DNTDDI_VERSION=0x501 -o balloon.exe main.c resources.o -lcomctl32
