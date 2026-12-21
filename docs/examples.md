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

The [CI fuzz job](../.github/workflows/fuzz.yml) runs Clang libFuzzer with ASan and UBSan for ten
minutes on pushes and pull requests to `main` or `master`. It saves failing inputs as workflow artifacts
for 14 days. The 30-minute job timeout also covers setup and compilation.

To run the same job locally, use a Conan profile for Clang, Ninja and a Clang installation with
libFuzzer. From the repository root, run the following commands with a fresh Conan home.

```sh
export CONAN_HOME="$PWD/build/fuzz-conan"
export CC=clang CXX=clang++
conan profile detect
bash ci/fuzz.sh 600
```

The argument sets the fuzzing time in seconds. The script builds both the library and the harness with
coverage instrumentation, generates seeds for every dialect and stores the evolving corpus in
`build/fuzz/corpus`. Replay a failure by passing its file path to
`build/fuzz/build/Release/bin/9p-fuzz-parser`.

Keep a failing input as a regression test with an explicit expected result.
