"""Compile the small integer-only Rust UI controller through C++ when rustc is unavailable."""
from pathlib import Path
import re
import sys

source = Path(__file__).with_name("main.rs").read_text()
source = source.replace('#![windows_subsystem = "windows"]', '#include <windows.h>')
source = source.replace("#[no_mangle]", "")
source = re.sub(r"static mut (\w+): i32", r"static int \1", source)
source = re.sub(r"let (?:mut )?(\w+): i32", r"int \1", source)
source = re.sub(r"(\w+): i32", r"int \1", source)
source = re.sub(r'(pub unsafe extern "C" )?fn (\w+)\(([^)]*)\)( -> i32)?',
                lambda m: ('extern "C" ' if m[1] else '') + ('int' if m[4] else 'void') +
                ' ' + m[2] + '(' + m[3] + ')', source)
source = re.sub(r"\b(if|while) ([^{\n]+?) \{", r"\1 (\2) {", source)
source = source.replace("void main()", "int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int)")
source = source.replace("std::process::exit(unsafe { run() });", "return run();")
source = source.replace("// All callbacks", 'extern "C" void refresh_theme();\n// All callbacks')
Path(sys.argv[1]).write_text(source)


