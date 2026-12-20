# This scripts generates single header doom.


import glob
import re
import os


files = []
code_files = []
done_files = []
final:str = ""


class File:
    def __init__(self, filename) -> None:
        with open(filename, "r") as file:
            self.content = file.read()
        
        # Find headers
        self.headers = re.findall(r'#include \"(\w+\.h)\"', self.content)

        # Comment out includes
        # Special handling is needed for OS files. They include system headers, and
        # we can't comment those out. Only comment out quoted includes for them.
        if os.path.basename(filename) in ("doom_libc.c", "doom_posix.c", "doom_win32.c"):
            self.content = re.sub(r'^(#include[ \t]+"[^"]*")', r'/* \1 */', self.content, flags=re.MULTILINE)
        else:
            self.content = re.sub(r'^(#include[ \t]+(?:"[^"]*"|<[^>]*>))', r'/* \1 */', self.content, flags=re.MULTILINE)

        # Remove copyrighted block of text at the top (We include copyright at the top of the PureDOOM.h)
        self.content = re.sub(r'^(?:[ \t]*/\*[^\n]*\*/[ \t]*\n|[ \t]*\n)+', '', self.content)

        # Clean up some "logs" at the end of the file
        self.content = re.sub(r'/\*-----------------------------------------------------------------------------\s*\*/\n/\*\s*\*/\n/\*\s*\$Log:\$\s*\*/\n/\*\s*\*/\n/\*-----------------------------------------------------------------------------\s*\*/', '', self.content)

        self.name = os.path.basename(filename)

    def __repr__(self) -> str:
        return self.name + " -> " + str(self.headers)


# Collect headers
headers = glob.glob(r'../src/DOOM/*.h')
headers.sort() # To make it predictable
for header in headers:
    if header.endswith("DOOM.h") or header.endswith("d_french.h"):
        continue # We'll do that one manually later, and first
    files.append(File(header))

# Collect code files
codes = glob.glob(r'../src/DOOM/*.c')
codes.sort() # To make it predictable
for code in codes:
    code_files.append(File(code))

# Start with DOOM.h
with open("../src/DOOM/DOOM.h", "r") as header:
    final += header.read()
print("Concat: DOOM.h")
done_files.append("DOOM.h")

# Concat files as long as there are to concat
while len(files) > 0:
    # Find the first file where it's dependencies have been done
    found = False
    for file in files:
        has_dependencies = False
        for header in file.headers:
            if header not in done_files:
                has_dependencies = True
                break
        if has_dependencies:
            continue # Pick a different file
        found = True
        print("Concat: " + file.name)
        final += file.content
        done_files.append(file.name)
        files.remove(file)
        break
    if not found:
        print("Cycling includes: " + str(files))
        exit(1)

final += File("../src/os/doom_os.h").content

final += "\n#if defined(DOOM_IMPLEMENTATION)\n"

# Append all code files after
for file in code_files:
    print("Concat: " + file.name)
    final += file.content

# Append OS-specific backend implementations
print("Concat: doom_libc.c")
final += File("../src/os/doom_libc.c").content
final += "\n#if defined(WIN32) || defined(_WIN32)\n"
print("Concat: doom_win32.c")
final += File("../src/os/doom_win32.c").content
final += "\n#else\n"
print("Concat: doom_posix.c")
final += File("../src/os/doom_posix.c").content
final += "\n#endif\n"

final += "\n#endif /* DOOM_IMPLEMENTATION */\n"

# Output single header
with open("../PureDOOM.h", "w") as file:
    file.write(final)
