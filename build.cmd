@echo off
dlltool -d sqlite.def -l sqlite.a || exit /b 1
g++ -std=c++17 -O1 -s -static -D_WIN32_WINNT=0x0A00 main.cpp sqlite.a -o gpumonitor.exe -lws2_32 -lcrypt32 -lbcrypt
