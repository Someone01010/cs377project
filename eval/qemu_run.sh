#!/bin/bash
# usage: qemu_run.sh KERNEL FSIMG "command" MAX_SECONDS
# Boots xv6 on one CPU, types the command, and prints the console output.
# It stops as soon as the program prints a line starting with "# done", or
# after MAX_SECONDS.
out=$(mktemp)
fifo=$(mktemp -u)
mkfifo "$fifo"
qemu-system-riscv64 -machine virt -bios none -kernel "$1" -m 128M -smp 1 \
  -nographic -global virtio-mmio.force-legacy=false \
  -drive file="$2",if=none,format=raw,id=x0 \
  -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0 \
  < "$fifo" > "$out" 2>&1 &
q=$!
exec 3> "$fifo"
sleep 3
echo "$3" >&3
for ((i = 0; i < $4; i++)); do
  sleep 1
  grep -q "^# done" "$out" && break
  kill -0 $q 2>/dev/null || break
done
sleep 1
kill $q 2>/dev/null
wait $q 2>/dev/null
exec 3>&-
cat "$out"
rm -f "$fifo" "$out"
exit 0
