#!/bin/bash
# usage: qemu_run.sh KERNEL FSIMG "command" WAIT_SECONDS
( sleep 3; echo "$3"; sleep $4 ) | timeout $(( $4 + 20 )) qemu-system-riscv64 -machine virt -bios none -kernel "$1" -m 128M -smp 1 -nographic -global virtio-mmio.force-legacy=false -drive file="$2",if=none,format=raw,id=x0 -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0 2>&1
