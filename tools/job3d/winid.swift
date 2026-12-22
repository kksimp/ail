// Prints the number of the largest on-screen window of the program named on the
// command line, for `screencapture -l` (tools/job3d/job.sh).
import CoreGraphics

let owner = CommandLine.arguments[1]
let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
var best = 0
var area = 0.0
for w in all {
    let name = (w[kCGWindowOwnerName as String] as? String ?? "").replacingOccurrences(of: " ", with: "")
    let size = w[kCGWindowBounds as String] as? [String: Double] ?? [:]
    let covered = (size["Width"] ?? 0) * (size["Height"] ?? 0)
    if name == owner && covered > area {
        area = covered
        best = w[kCGWindowNumber as String] as? Int ?? 0
    }
}
if best != 0 { print(best) }
