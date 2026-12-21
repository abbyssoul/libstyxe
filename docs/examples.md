# Examples and fuzz testing

Build the examples with `make examples`. These programs handle files and standard input outside
the Sans-I/O library. For a Debug build, substitute `build/Debug/bin` below.

## Generate and inspect messages

[9p-corpus](../examples/9p-corpus.cpp) writes one binary file per supported message.
Use a separate directory per dialect because common operations have the same file names.
[9pdecode](../examples/9pdecode.cpp) prints the messages using the selected dialect.

```sh
bin=build/Release/bin
for version in 9P2000 9P2000.u 9P2000.e 9P2000.L; do
    dir="build/seeds/$version"
    mkdir -p "$dir"
    "$bin/9p-corpus" "$dir" "$version"
    "$bin/9pdecode" -p "$version" "$dir"/*
    "$bin/9p-fuzz-parser" "$dir"/*
done
```

## Exercise the parser

[9p-fuzz-parser](../examples/9p-fuzz-parser.cpp) reads one frame per file up to `kMaxMessageSize`.
It tries all four dialects. Rejection is an ordinary outcome for malformed input. On success it checks
that the reader consumed the whole frame and that encoding the parsed message reproduces every byte.
The [wire tests](../test/test_conformance.cpp) independently check message codes, field lengths and
dispatch so that a shared encoder and decoder mistake cannot pass on round trips alone.

For coverage-guided fuzzing, compile the library sources and the harness with Clang and libFuzzer.
Set `SOLACE` to the installed libsolace package directory containing `include` and `lib`.
The `STYXE_LIBFUZZER` definition leaves `main` to libFuzzer. Run from the repository root after
generating the seed files above.

```sh
clang++ -std=c++17 -g -O1 -fno-omit-frame-pointer -DSTYXE_LIBFUZZER \
    -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all \
    -Iinclude -isystem "$SOLACE/include" src/*.cpp examples/9p-fuzz-parser.cpp \
    "$SOLACE/lib/libsolace.a" -o build/fuzz
mkdir -p build/corpus
build/fuzz -runs=100000 -max_len=8192 build/corpus build/seeds/*
```

Keep a failing input as a regression test with an explicit expected result.
