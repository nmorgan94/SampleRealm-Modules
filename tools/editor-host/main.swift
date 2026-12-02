// Opens a plugin's Audio Unit editors as a host would, above every other app's windows, for measure.sh.
// usage: editor-host <type> <subtype> <manufacturer> <editors> [audio]
// With audio an effect is fed a tone and an instrument is played notes, neither heard.
// Twenty seconds after the last editor opens it prints one line: how many windows the system counts as
// visible and how many pages drew. It runs until it's killed.
import AVFoundation
import Cocoa
import CoreAudioKit
import WebKit

func fourCharCode(_ text: String) -> OSType { text.utf8.reduce(0) { ($0 << 8) | OSType($1) } }

let arguments = CommandLine.arguments
guard arguments.count >= 5, let editorCount = Int(arguments[4]) else {
    print("usage: editor-host <type> <subtype> <manufacturer> <editors> [audio]")
    exit(2)
}

let description = AudioComponentDescription(componentType: fourCharCode(arguments[1]), componentSubType: fourCharCode(arguments[2]),
                                            componentManufacturer: fourCharCode(arguments[3]), componentFlags: 0, componentFlagsMask: 0)
let withAudio = arguments.count > 5 && arguments[5] == "audio"
let isEffect = arguments[1] == "aufx"
let secondsBeforeReport = 20.0

let application = NSApplication.shared
application.setActivationPolicy(.regular)

let engine = AVAudioEngine()
engine.mainMixerNode.outputVolume = 0
let format = engine.mainMixerNode.outputFormat(forBus: 0)

// A pulsing 220 Hz tone at about -12 dB, so meters and visuals keep moving. Never heard: the mixer is at 0
func toneSource() -> AVAudioSourceNode {
    var phase = 0.0
    var pulse = 0.0
    let sampleRate = format.sampleRate
    return AVAudioSourceNode(format: format) { _, _, frameCount, audioBufferList -> OSStatus in
        let buffers = UnsafeMutableAudioBufferListPointer(audioBufferList)
        for frame in 0 ..< Int(frameCount) {
            phase += 2 * Double.pi * 220 / sampleRate
            pulse += 2 * Double.pi * 2 / sampleRate
            let sample = Float(0.25 * sin(phase) * (0.55 + 0.45 * sin(pulse)))
            for buffer in buffers { buffer.mData!.assumingMemoryBound(to: Float.self)[frame] = sample }
        }
        return noErr
    }
}

// An instrument is played instead: 16ths at 174 bpm, loud and soft by turns
let noteSeconds = 60.0 / 174 / 4
var noteTimer: DispatchSourceTimer?

@MainActor func playNotes() {
    let senders = units.compactMap { $0.auAudioUnit.scheduleMIDIEventBlock }
    if senders.count != units.count {
        print("Not a valid measurement: \(units.count - senders.count) of \(units.count) instruments take no notes, so would be measured silent.")
        exit(1)
    }
    var count = 0
    let timer = DispatchSource.makeTimerSource(queue: .main)
    timer.schedule(deadline: .now(), repeating: noteSeconds)
    timer.setEventHandler {
        let velocity: UInt8 = count % 4 == 0 ? 120 : 70
        count += 1
        for send in senders {
            send(AUEventSampleTimeImmediate, 0, 3, [0x80, 36, 0])
            send(AUEventSampleTimeImmediate, 0, 3, [0x90, 36, velocity])
        }
    }
    timer.resume()
    noteTimer = timer
}

var units: [AVAudioUnit] = []
var windows: [NSWindow] = []
let started = Date()
let screen = NSScreen.main!.visibleFrame

// Side by side, so none covers another while a screenful fits
@MainActor func place(_ window: NSWindow, at index: Int) {
    let size = window.frame.size
    let columns = max(1, Int(screen.width / size.width))
    let rows = max(1, Int(screen.height / size.height))
    let slot = index % (columns * rows)
    let lap = CGFloat(index / (columns * rows)) * 24
    window.setFrameOrigin(NSPoint(x: screen.minX + CGFloat(slot % columns) * size.width + lap,
                                  y: screen.maxY - CGFloat(slot / columns + 1) * size.height - lap))
}

@MainActor func webView(in view: NSView) -> WKWebView? {
    if let found = view as? WKWebView { return found }
    return view.subviews.lazy.compactMap { webView(in: $0) }.first
}

// A page that never drew is one flat colour
func hasPicture(_ image: NSImage) -> Bool {
    guard let data = image.tiffRepresentation, let bitmap = NSBitmapImageRep(data: data) else { return false }
    var colours = Set<String>()
    for row in 1 ..< 16 {
        for column in 1 ..< 16 {
            guard let colour = bitmap.colorAt(x: bitmap.pixelsWide * column / 16, y: bitmap.pixelsHigh * row / 16) else { continue }
            colours.insert(String(format: "%.2f %.2f %.2f", colour.redComponent, colour.greenComponent, colour.blueComponent))
        }
    }
    return colours.count >= 8
}

// A full-size picture of each page would stay in the memory measure.sh reads afterwards
let snapshotWidth = 240

@MainActor func report() {
    let visible = windows.filter { $0.occlusionState.contains(.visible) }.count
    let pages = windows.compactMap { $0.contentView.flatMap { webView(in: $0) } }
    var drawn = 0
    var answered = 0

    let finish = {
        print("windows visible \(visible)/\(windows.count), pages drawn \(drawn)/\(windows.count), in front \(NSApp.isActive)")
        fflush(stdout)
    }

    if pages.isEmpty { finish(); return }

    let small = WKSnapshotConfiguration()
    small.snapshotWidth = NSNumber(value: snapshotWidth)

    for page in pages {
        page.takeSnapshot(with: small) { image, _ in
            if let image, hasPicture(image) { drawn += 1 }
            answered += 1
            if answered == pages.count { finish() }
        }
    }
}

for index in 0 ..< editorCount {
    AVAudioUnit.instantiate(with: description, options: .loadInProcess) { unit, error in
        guard let unit else { print("editor \(index) failed: \(String(describing: error))"); exit(1) }
        DispatchQueue.main.async {
            units.append(unit)
            if withAudio {
                engine.attach(unit)
                if isEffect {
                    let source = toneSource()
                    engine.attach(source)
                    engine.connect(source, to: unit, format: format)
                }
                engine.connect(unit, to: engine.mainMixerNode, format: format)
            }
            unit.auAudioUnit.requestViewController { controller in
                DispatchQueue.main.async {
                    guard let controller else { print("editor \(index) has no window"); exit(1) }
                    let window = NSWindow(contentViewController: controller)
                    window.title = "editor \(index + 1)"
                    place(window, at: index)
                    // Above other apps' windows whether or not macOS lets this app come to the front:
                    // a covered window's page is hidden and sent nothing, which is not what is being measured
                    window.level = .floating
                    window.orderFrontRegardless()
                    windows.append(window)
                    guard windows.count == editorCount else { return }

                    if withAudio { do { try engine.start() } catch { print("audio failed: \(error)"); exit(1) } }
                    if withAudio && !isEffect { playNotes() }
                    print(String(format: "opened in %.2f s", Date().timeIntervalSince(started)))
                    fflush(stdout)
                    NSApp.activate(ignoringOtherApps: true)
                    DispatchQueue.main.asyncAfter(deadline: .now() + secondsBeforeReport) { report() }
                }
            }
        }
    }
}

application.run()
