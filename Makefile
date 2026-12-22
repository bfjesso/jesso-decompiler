# the CLI is currently not up to date.

# jdc-cli:
# 	gcc -c -w ./src/cli/main.c -o main.o
# 	gcc -c -w ./src/disassembler/*.c
# 	gcc -c -w ./src/decompiler/*.c
# 	gcc -c -w ./src/elf-handler/*.c
# 	gcc *.o -o ./bin/linux/x64/cli/jdc

# debug-jdc-cli:
# 	gcc -g -O0 -c -w ./src/cli/main.c -o main.o
# 	gcc -g -O0 -c -w ./src/disassembler/*.c
# 	gcc -g -O0 -c -w ./src/decompiler/*.c
# 	gcc -g -O0 -c -w ./src/elf-handler/*.c
# 	gcc *.o -o ./bin/linux/x64/cli/debug-jdc

JDC_INCLUDES := -I./jdc-lib/src -I./jdc-gui/src
JDC_LIB := ./jdc-lib/bin/linux/x64/jdc.a
DEBUG_JDC_LIB := ./jdc-lib/bin/linux/x64/debug-jdc.a
JDC_GUI_LIB := ./jdc-gui/bin/linux/x64/jdc-gui.a

WXWIDGETS_CXXFLAGS := `../wxWidgets-3.2.10/gtk-build/wx-config --static --cxxflags`
WXWIDGETS_LIBS := `../wxWidgets-3.2.10/gtk-build/wx-config --static --libs core,base,stc,aui`

PYTHON_CFLAGS := $(shell python3-config --includes)
PYTHON_LIBS := $(shell python3-config --libs)
PYTHON_EMBED_LIBS := $(shell python3-config --embed --ldflags)
PYBIND11_CFLAGS := $(shell python3 -m pybind11 --includes)

.PHONY: jdc-lib
jdc-lib:
	gcc -c -w -fPIC ./jdc-lib/src/disassembler/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/disassembler/x86/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/disassembler/lc3/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/decompiler/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/elf-handler/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/pe-handler/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/save-handler/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/file-handler/*.c $(JDC_INCLUDES)
	gcc -c -w -fPIC ./jdc-lib/src/jdc-str/*.c $(JDC_INCLUDES)
	mkdir -p ./jdc-lib/bin/linux/x64
	ar rcs ./jdc-lib/bin/linux/x64/jdc.a *.o
	rm *.o

debug-jdc-lib:
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/disassembler/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/disassembler/x86/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/disassembler/lc3/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/decompiler/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/elf-handler/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/pe-handler/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/save-handler/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/file-handler/*.c $(JDC_INCLUDES)
	gcc -g -O0 -c -w -fPIC ./jdc-lib/src/jdc-str/*.c $(JDC_INCLUDES)
	mkdir -p ./jdc-lib/bin/linux/x64
	ar rcs ./jdc-lib/bin/linux/x64/debug-jdc.a *.o
	rm *.o

.PHONY: jdc-gui
jdc-gui: # this also builds a static library so that jdc-python does not need to rebuild the gui
	g++ -c -w -fPIC ./jdc-gui/src/gui/*.cpp $(JDC_INCLUDES) $(WXWIDGETS_CXXFLAGS) $(PYTHON_CFLAGS)
	mkdir -p ./jdc-gui/bin/linux/x64
	g++ -o ./jdc-gui/bin/linux/x64/jdc *.o $(JDC_LIB) $(WXWIDGETS_LIBS) $(PYTHON_EMBED_LIBS)
	ar rcs ./jdc-gui/bin/linux/x64/jdc-gui.a *.o
	rm *.o

debug-jdc-gui:
	g++ -g -O0 -c -w ./jdc-gui/src/gui/*.cpp $(JDC_INCLUDES) $(WXWIDGETS_CXXFLAGS) $(PYTHON_CFLAGS)
	mkdir -p ./jdc-gui/bin/linux/x64
	g++ -o ./jdc-gui/bin/linux/x64/debug-jdc *.o $(DEBUG_JDC_LIB) $(WXWIDGETS_LIBS) $(PYTHON_EMBED_LIBS)
	rm *.o

.PHONY: jdc-python
jdc-python:
	g++ -c -w -fPIC ./jdc-python/src/python/*.cpp $(JDC_INCLUDES) $(PYBIND11_CFLAGS) $(WXWIDGETS_CXXFLAGS)
	mkdir -p ./jdc-python/bin/linux/x64
	g++ -shared -o ./jdc-python/bin/linux/x64/jdc.so *.o $(JDC_GUI_LIB) $(JDC_LIB) $(PYTHON_LIBS) $(WXWIDGETS_LIBS) $(PYTHON_EMBED_LIBS)
	rm *.o

clean:
	rm *.o
