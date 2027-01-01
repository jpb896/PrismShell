CXX := x86_64-w64-mingw32-g++
CXXFLAGS := -std=c++20 -O2 -Wall -municode -mwindows
LDFLAGS := -static -static-libgcc -static-libstdc++ -lcomctl32 -lcomdlg32 -lshell32 -lgdi32 -luser32
all: notepad.exe wordpad.exe
notepad.exe: notepad/main.cpp common/os_era.h common/file_io.h
	$(CXX) $(CXXFLAGS) notepad/main.cpp -o notepad.exe $(LDFLAGS)
wordpad.exe: wordpad/main.cpp common/os_era.h common/file_io.h
	$(CXX) $(CXXFLAGS) wordpad/main.cpp -o wordpad.exe $(LDFLAGS)
clean:
	rm -f notepad.exe wordpad.exe
