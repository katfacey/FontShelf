# Font Shelf

A small, portable Windows font browser. Compare the same sentence across the font faces installed on your computer. Each preview includes the face name, so even symbol fonts are easy to identify.

## Beta 1 for Windows x64

Download **FontShelf-Windows-x64.zip** from [Releases](https://github.com/katfacey/FontShelf/releases), extract it, and double-click **FontShelf.exe**.

Scroll with the mouse wheel or use the arrow keys, Page Up, Page Down, Home, and End. Under **Theme**, choose **Follow system**, **Light**, or **Dark**. Font Shelf remembers your choice and reads the Windows font collection on each launch.

## Build

From an x64 Visual Studio Developer Command Prompt with the Windows SDK and an MSVC-targeting Rust toolchain installed, run `build.cmd`. It compiles the Windows rendering layer in C++ and links it to the Rust UI controller.

The distributed Beta 1 executable used the included Python bootstrap translator for the Rust controller and MSVC for native compilation. The standard rustc build was not tested for this release. The packaged build was tested on Windows with 586 font faces, including mouse-wheel scrolling, Home/End navigation, and theme switching.

## AI disclosure

OpenAI Codex generated the source code, build scripts, documentation, and this beta package from the project owner's specification and visual mockup. Automated checks covered the interactions listed above. This beta may contain bugs.
