#!/bin/zsh
# What a plugin's open editors cost: CPU as a share of one core and memory, for the host and WebKit together.
# macOS only. Measures the installed Audio Unit, so build the plugin first. Its windows come to the front.
#
# usage: tools/editor-host/measure.sh <type> <subtype> <manufacturer> <editors> [audio]
#   JUCE-Starter:  tools/editor-host/measure.sh aufx Plgn Cmpy 4 audio
#
# Fails when a window was covered or a page didn't draw: the numbers would be for something else.

here=${0:a:h}
host=$here/../../build-tools/editor-host
settleSeconds=15
measureSeconds=20

if (( $# < 4 )); then sed -n '2,8p' $0; exit 2; fi

if [[ ! -x $host || $here/main.swift -nt $host ]]; then
    mkdir -p ${host:h}
    swiftc -O $here/main.swift -o $host || exit 1
fi

report=$(mktemp)
webKitBefore=$(pgrep -f "com.apple.WebKit" | sort)
$host $1 $2 $3 $4 $5 > $report 2>&1 &
hostProcess=$!
sleep $settleSeconds

if ! kill -0 $hostProcess 2>/dev/null; then cat $report; exit 1; fi

webKitProcesses=($(comm -13 <(echo "$webKitBefore") <(pgrep -f "com.apple.WebKit" | sort)))

# ps reports a process's CPU time so far as minutes:seconds
cpuSeconds() { ps -o time= -p $1 2>/dev/null | awk -F: '{ print ($1 * 60) + $2 }' }
cpuSecondsOf() { local total=0; for process in $@; do total=$(( total + $(cpuSeconds $process) )); done; echo $total }
megabytes() {
    local size=$(footprint $1 2>/dev/null | grep -m1 -i "phys_footprint:" | sed 's/.*phys_footprint: *//')
    [[ $size == *KB ]] && echo $(( ${size% KB} / 1024.0 )) || echo ${size% MB}
}

hostBefore=$(cpuSeconds $hostProcess)
webKitCpuBefore=$(cpuSecondsOf $webKitProcesses)
sleep $measureSeconds
hostCpu=$(( ($(cpuSeconds $hostProcess) - hostBefore) * 100.0 / measureSeconds ))
webKitCpu=$(( ($(cpuSecondsOf $webKitProcesses) - webKitCpuBefore) * 100.0 / measureSeconds ))

hostMemory=$(megabytes $hostProcess)
webKitMemory=0
for process in $webKitProcesses; do webKitMemory=$(( webKitMemory + $(megabytes $process) )); done

kill $hostProcess 2>/dev/null
wait $hostProcess 2>/dev/null

printf "%s editors%s: cpu %.1f%% (host %.1f%%, WebKit %.1f%%), memory %.0f MB (host %.0f, WebKit %.0f in %d processes) | %s\n" \
    $4 "${5:+ with audio}" $(( hostCpu + webKitCpu )) $hostCpu $webKitCpu $(( hostMemory + webKitMemory )) $hostMemory $webKitMemory ${#webKitProcesses} \
    "$(tr '\n' ' ' < $report)"

grep -q "windows visible $4/$4, pages drawn $4/$4" $report && exit 0
echo "Not a valid measurement: every window must be visible and every page drawn."
exit 1
