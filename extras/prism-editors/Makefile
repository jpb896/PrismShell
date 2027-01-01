CXX := x86_64-w64-mingw32-g++
WINDRES := x86_64-w64-mingw32-windres
CXXFLAGS := -std=c++20 -O2 -Wall -municode -mwindows
LDFLAGS := -static -static-libgcc -static-libstdc++ -lcomctl32 -lcomdlg32 -lshell32 -lgdi32 -luser32 -lole32 -luuid -loleaut32 -ldwmapi -lshlwapi -lpropsys

all: notepad.exe wordpad.exe

notepad_res.o: app.rc common/app.manifest $(wildcard res/notepad_*.ico)
	$(WINDRES) -DPRISM_NOTEPAD app.rc -o $@

wordpad_res.o: app.rc common/app.manifest $(wildcard res/writer_*.ico) $(wildcard res/*.bmp) wordpad/writer_ribbon.rc wordpad/writer_ribbon.bml
	$(WINDRES) -DPRISM_WORDPAD app.rc -o $@

notepad.exe: notepad/main.cpp common/os_era.h common/file_io.h common/shell_icons.h common/app_icons.h notepad_res.o
	$(CXX) $(CXXFLAGS) notepad/main.cpp notepad_res.o -o notepad.exe $(LDFLAGS)

wordpad.exe: wordpad/main.cpp common/os_era.h common/file_io.h common/native_ribbon.h common/prism_ribbon.h wordpad/ruler.h common/app_icons.h wordpad_res.o
	$(CXX) $(CXXFLAGS) wordpad/main.cpp wordpad_res.o -o wordpad.exe $(LDFLAGS)

clean:
	rm -f notepad_res.o wordpad_res.o notepad.exe wordpad.exe




