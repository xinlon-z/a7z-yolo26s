# Contributing

Run `make test`, `python3 -m unittest discover -s tests` and `bash -n tools/convert.sh` before submitting changes. Format C++ with the checked-in clang-format configuration.

For a board change, include the kernel and VIPLite versions, NBG digest, input format, number of frames and the summary from `tools/benchmark.py`. Compare detection rows before reporting a speedup. Explain any change in thresholds, model, calibration or dropped frames.

Keep vendor headers, additional models, raw footage, device credentials, local paths and executables out of commits. Changes to the bundled model require updated checksums, source provenance, license review and a new board benchmark. Use synthetic examples for regressions. Only submit material that you can contribute under the repository license.
