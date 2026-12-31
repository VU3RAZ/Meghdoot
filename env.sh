# source this file: puts Blood and, when there is a private copy, its C compiler on PATH
export PATH="$HOME/.blood/bin:$PATH"
for c in "$HOME"/.local/llvm-*/bin; do
    if [ -x "$c/clang" ]; then export PATH="$c:$PATH" BLOOD_CC="$c/clang"; fi
done
