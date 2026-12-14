#!/usr/bin/env bash
# Run in the repository root with FFmpeg and libx264 on a development host.
set -eu
ffmpeg -nostdin -n -loglevel error -f lavfi -i 'testsrc2=size=1280x720:rate=30' \
  -frames:v 3 -an -c:v libx264 -threads 1 -crf 24 -pix_fmt yuv420p \
  -movflags +faststart tests/smoke.mp4
