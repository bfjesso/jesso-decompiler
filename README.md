# Jesso Decompiler
Jesso Decompiler is a static file analyzer. It supports disassembling x86/x86-64 and LC-3 instructions, and can decompile 
them to C code. JDC handles ELF and PE file formats, though any file can be loaded and interpreted as an executable.

The GUI is made using [wxWidgets](https://wxwidgets.org).

In the GUI, there is an embedded Python terminal that uses [pybind11](https://pybind11.readthedocs.io/en/stable/index.html). 
As of now, only jdc-lib structs and data stored in the GUI are accessible. I have not exposed any functions in Python yet.

This is still mostly a work in progress. 
I am developing the decompiler and disassemblers as I come accross new instructions and patterns when testing with various binaries.
Right now the x86/x86-64 disassembler is implemented for all opcodes that appear in the Intel Manual's opcode maps. Though this does not cover all of Intel's instruction sets.

![Screenshot of the Jesso Decompiler on Windows 11](./jdc-screenshot.png)

# Installation
If you try to run a precompiled binary on Linux, you may need to install the wxWidgets GTK library. 
You can do that with this command if you are on a Debian system.
```bash
sudo apt install libwxgtk3.2-1
```
## Compiling
### Linux
To compile the GUI on Linux you will need gcc, g++, and make. 
You will also need to install [wxWidgets verison 3.2.10](https://github.com/wxWidgets/wxWidgets/releases/tag/v3.2.10) and configure it. The Makefile for JDC assumes that the path to wx-config is: 
```
"../wxWidgets-3.2.10/gtk-build/wx-config"
```
You will have to update the Makefile if wxWidgets is not installed there.

You also need Python3 installed to build the GUI since the embedded python console is included.

After cloning this repository, you need to build jdc-lib first and then jdc-gui.
```bash
git clone https://github.com/bfjesso/jesso-decompiler.git
cd jesso-decompiler
make jdc-lib
make jdc-gui
```

If you want to use the embedded Python module in the GUI, you need to build jdc-python after building jdc-lib.
You also need Python3 and pybind11 installed.
```bash
make jdc-python
```
After building jdc.so, this file needs to be in the same directory as the jdc executable so that it can be loaded.

### Windows
You can use the Visual Studio projects included in this repository to build JDC. You must build jdc-lib before jdc-gui.
You will also need to have a build of wxWidgets 3.2.10 and Python. 

The jdc-gui project uses an environment variable called "WXWIN", which should be the location of the folder containing the wxWidgets "include" and "lib" folders.
It also uses an environment variable called "PYTHON_PATH" for the directory of Python.

If you you want to use the embedded Python module in the GUI, you have to build jdc-lib first and then jdc-python.
You will need pybind11 installed. jdc-python uses an environment variable called "PYBIND11_PATH", which should be the path where pybind11 is installed.
After building jdc-python, copy the jdc.pyd file to the same directory of jdc.exe.