// screcord output.mp4 program [args...]
//
// Runs program (from its own directory) and records its window and its
// sound with ScreenCaptureKit until it exits: H.264 1440x1080 at up to 60
// fps (frames come when the window changes) and AAC stereo 48 kHz, in an
// MP4 for YouTube. Only the window is recorded, not the desktop or the
// cursor, and not the title bar: the program is second, whose picture is
// 4:3 and fills the window's width. Don't toggle full screen while it
// records; the crop is set from the window as it opens. record.sh builds
// and runs it.
//
// The program is run with SR_RECORD_WAIT set: second then waits, its
// window black, until it gets SIGUSR1, sent once the recording has
// started, so the movie has it from its first frame (and record.sh's
// timings for -u start with the movie).
//
// The app it's run from (Terminal, VS Code) needs the Screen Recording
// permission (System Settings > Privacy & Security).

import AppKit
import AVFoundation
import Foundation
import ScreenCaptureKit

final class Recorder: NSObject, SCStreamDelegate, SCRecordingOutputDelegate {
	var finished = false
	var pid: pid_t = 0

	func recordingOutputDidStartRecording(_ r: SCRecordingOutput) {
		print("screcord: recording")
		kill(pid, SIGUSR1)
	}
	func recordingOutputDidFinishRecording(_ r: SCRecordingOutput) {
		finished = true
	}
	func recordingOutput(_ r: SCRecordingOutput, didFailWithError e: Error) {
		print("screcord: recording failed: \(e.localizedDescription)")
		finished = true
	}
	// (the window going away as the program exits stops the stream too)
	func stream(_ s: SCStream, didStopWithError e: Error) {}
}

setvbuf(stdout, nil, _IOLBF, 0)
_ = NSApplication.shared	// ScreenCaptureKit needs a window server connection

let args = CommandLine.arguments
guard args.count >= 3 else {
	print("usage: screcord output.mp4 program [args...]")
	exit(2)
}
let out = URL(fileURLWithPath: args[1])
if FileManager.default.fileExists(atPath: out.path) {
	print("screcord: \(out.path) exists")
	exit(2)
}

let program = URL(fileURLWithPath: args[2])
let p = Process()
p.executableURL = program
p.currentDirectoryURL = program.deletingLastPathComponent()
p.arguments = Array(args[3...])
p.standardOutput = FileHandle.nullDevice	// (second prints the fps)
var env = ProcessInfo.processInfo.environment
env["SR_RECORD_WAIT"] = "1"
p.environment = env
try p.run()

// its window, once it's open and has stopped growing (it opens with an
// animation)
var window: SCWindow?
var steady = 0
for _ in 0..<100 {
	let content = try await SCShareableContent.excludingDesktopWindows(false,
					onScreenWindowsOnly: true)
	let found = content.windows.first {
		$0.owningApplication?.processID == p.processIdentifier &&
			$0.frame.width >= 320
	}
	steady = found != nil && found?.frame == window?.frame ? steady + 1 : 0
	window = found
	if steady == 3 { break }
	try await Task.sleep(nanoseconds: 100_000_000)
}
guard let w = window else {
	print("screcord: no window")
	p.terminate()
	exit(1)
}

let cfg = SCStreamConfiguration()
cfg.width = 1440
cfg.height = 1080
// The picture fills the window's width, 4:3, below the title bar. 8 points
// in from each edge leaves out the rounded corners; the crop must stay 4:3,
// or it's scaled to fit with a black band.
let inset = 8.0
let cropW = w.frame.width - 2 * inset
cfg.sourceRect = CGRect(x: inset, y: w.frame.height - w.frame.width * 3 / 4 + inset,
			width: cropW, height: cropW * 3 / 4)
cfg.minimumFrameInterval = CMTime(value: 1, timescale: 60)
cfg.showsCursor = false
cfg.ignoreShadowsSingleWindow = true
cfg.capturesAudio = true
cfg.sampleRate = 48000
cfg.channelCount = 2
cfg.queueDepth = 8

let rec = Recorder()
rec.pid = p.processIdentifier
let stream = SCStream(filter: SCContentFilter(desktopIndependentWindow: w),
			configuration: cfg, delegate: rec)
let rcfg = SCRecordingOutputConfiguration()
rcfg.outputURL = out
rcfg.outputFileType = .mp4
rcfg.videoCodecType = .h264
try stream.addRecordingOutput(SCRecordingOutput(configuration: rcfg, delegate: rec))
try await stream.startCapture()

while p.isRunning {
	try await Task.sleep(nanoseconds: 200_000_000)
}
try? await stream.stopCapture()
for _ in 0..<50 where !rec.finished {
	try await Task.sleep(nanoseconds: 100_000_000)
}
print("screcord: wrote \(out.path)")
