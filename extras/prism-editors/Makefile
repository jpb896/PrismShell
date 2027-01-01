CXX := x86_64-w64-mingw32-g++
WINDRES := x86_64-w64-mingw32-windres
CXXFLAGS := -std=c++20 -O2 -Wall -municode -mwindows
LDFLAGS := -static -static-libgcc -static-libstdc++ -lcomctl32 -lcomdlg32 -lshell32 -lgdi32 -luser32 -lole32 -luuid -loleaut32 -ldwmapi -lshlwapi -lpropsys

all: notepad.exe wordpad.exe

app_res.o: app.rc common/app.manifest
	$(WINDRES) app.rc -o app_res.o

notepad.exe: notepad/main.cpp common/os_era.h common/file_io.h app_res.o
	$(CXX) $(CXXFLAGS) notepad/main.cpp app_res.o -o notepad.exe $(LDFLAGS)

wordpad.exe: wordpad/main.cpp common/os_era.h common/file_io.h app_res.o
	$(CXX) $(CXXFLAGS) wordpad/main.cpp app_res.o -o wordpad.exe $(LDFLAGS)

clean:
	rm -f app_res.o notepad.exe wordpad.exe




