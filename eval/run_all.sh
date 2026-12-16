#!/bin/bash
# Run from the repo root after: make CPUS=1 kernel/kernel fs.img
set -e
mkdir -p eval/results
for p in 0 1 2; do
  cp fs.img /tmp/fs.$p.img
  eval/qemu_run.sh kernel/kernel /tmp/fs.$p.img "evaltest $p 12" 400 > eval/results/raw_p$p.log
  eval/qemu_run.sh kernel/kernel /tmp/fs.$p.img "evaltest $p 10 stream" 400 > eval/results/stream_p$p.log
  eval/qemu_run.sh kernel/kernel /tmp/fs.$p.img "evaltest $p 12 extra" 400 > eval/results/extra_p$p.log
done
python3 eval/analyze.py eval/results eval/figures
