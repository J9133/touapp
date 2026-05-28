x86_64-w64-mingw32-windres ./resource.rc -o ./resource.o

x86_64-w64-mingw32-g++ ./resource.o ./main.cpp -o ./main.exe \
    -static-libgcc -mwindows -static-libstdc++ \
    -ladvapi32 -lkernel32 -lshell32 -lwininet -lole32 -loleaut32 -ltaskschd