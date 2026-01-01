build()
{
    windres -c 65001 -DUNICODE $statefarm -o resourc$exesuffix.o resource.rc
    gcc -mwindows -municode -m32 -march=i486 -O3 -DNTDDI_VERSION=0x501 $statefarm -o balloon$exesuffix.exe main.c resourc$exesuffix.o -lcomctl32 $extralibs
}

statefarm=-DSTATE_FARM_IS_THERE=${1:-0}
extralibs=
exesuffix=
build

statefarm=-DSTATE_FARM_IS_THERE=1
extralibs=-lwinmm
exesuffix=f
build
