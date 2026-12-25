# Local MSVC toolchain scanner

The scanner performs static filesystem inspection only. It discovers Visual Studio roots and
MSVC toolset directories, enumerates Host/Target compiler-tool layouts, and reads executable
file/product version resources on Windows. It does not launch cl.exe, link.exe, or any other
discovered executable.

Use `nexcomp toolchains [visual-studio-root]` or set `NEXCOMP_VS_ROOT`.
