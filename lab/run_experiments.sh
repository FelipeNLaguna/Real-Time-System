#!/bin/bash
# Runs the measurements of items 4, 5 and 6 of the project.
#
# Usage (from lab/, after "make" in the root of the repository):
#   ./run_experiments.sh            all cores
#   ./run_experiments.sh 0          only core 0 (the case of the response time analysis)
#
# Produces, with the prefixes noload and load:
#   <prefix>_y.dat, <prefix>_x_r.dat, <prefix>_timing_*.dat   (written by ./main)
#   <prefix>_display.txt                                       (what the display printed)
#   <prefix>_ps.txt                                            (item 6, taken at t ~ 5 s)
# and then runs plot_project.py (figures/ + tables).

CORES="$1"
if [ -n "$CORES" ]; then
    PIN="taskset -c $CORES"   # every thread created by main inherits this mask
else
    PIN=""
fi

if ! command -v hackbench > /dev/null; then
    echo "hackbench not found: sudo apt install rt-tests" >&2
    exit 1
fi

sudo -v || exit 1   # ask the password once, before the runs

# ps -axHo ... shows one line per thread (H); grep keeps the header and ./main
take_ps() {
    sleep 5
    ps -axHo pid,policy,ni,pri,rtprio,pcpu,psr,cmd | grep -E "PID|[.]/main" > "$1"
}

run() {
    local prefix="$1"
    take_ps "${prefix}_ps.txt" &
    local ps_pid=$!
    sudo $PIN ./main "$prefix" > "${prefix}_display.txt"
    echo "$prefix: exit=$?"
    wait $ps_pid   # only the ps: a plain "wait" would also wait for the hackbench loop
    sudo chown "$USER" "${prefix}"_*.dat "${prefix}_display.txt"
}

echo "=== no load ==="
run noload

echo "=== with load (hackbench) ==="
# hackbench runs in a loop in background while ./main runs; it uses the same
# cores as main, otherwise it would not compete with the real-time tasks
( while true; do $PIN hackbench -g 10 -l 10000 > /dev/null 2>&1; done ) &
LOAD_PID=$!
sleep 2
run load
kill $LOAD_PID
wait $LOAD_PID 2> /dev/null
pkill hackbench

tail -12 noload_display.txt
tail -12 load_display.txt
python3 plot_project.py noload load
