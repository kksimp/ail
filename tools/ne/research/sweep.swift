// Neural Engine research for kksimp/ail#1956 (measurement only, not part of the toolchain): for one compiled Core ML
// model and one compute-unit setting, where MLComputePlan says each op runs, the load time, the time of a prediction,
// and how far the output is from the CPU-only output. usage: sweep MODEL.mlmodelc UNITS(cpu|gpu|ne|all) SECONDS [REF.bin]
// Writes the output as raw fp16 to MODEL.UNITS.bin so a later run can compare against the CPU's.
import CoreML
import Foundation

let args = CommandLine.arguments
let url = URL(fileURLWithPath: args[1])
let units = args[2]
let cfg = MLModelConfiguration()
switch units {
case "cpu": cfg.computeUnits = .cpuOnly
case "gpu": cfg.computeUnits = .cpuAndGPU
case "ne": cfg.computeUnits = .cpuAndNeuralEngine
default: cfg.computeUnits = .all
}
let name = url.deletingPathExtension().lastPathComponent

func planLine() async -> String {
    if #available(macOS 14.4, *) {
        do {
            let plan = try await MLComputePlan.load(contentsOf: url, configuration: cfg)
            guard case let .program(program) = plan.modelStructure, let main = program.functions["main"] else { return "plan: not a program" }
            var count: [String: Int] = [:]
            var cost: [String: Double] = [:]
            func walk(_ ops: [MLModelStructure.Program.Operation]) {
                for op in ops {
                    var dev = "none"
                    if let u = plan.deviceUsage(for: op) {
                        switch u.preferred {
                        case .cpu: dev = "cpu"
                        case .gpu: dev = "gpu"
                        case .neuralEngine: dev = "ne"
                        default: dev = "other"
                        }
                    }
                    if op.operatorName.hasPrefix("const") { dev = "const" }
                    count[dev, default: 0] += 1
                    cost[dev, default: 0] += plan.estimatedCost(of: op)?.weight ?? 0
                    for b in op.blocks { walk(b.operations) }
                }
            }
            walk(main.block.operations)
            return "plan: " + count.keys.sorted().map { "\($0)=\(count[$0]!) ops/\(String(format: "%.0f", 100 * cost[$0]!))%" }.joined(separator: " ")
        } catch { return "plan: failed \(error)" }
    }
    return "plan: needs macOS 14.4"
}

let sem = DispatchSemaphore(value: 0)
var planText = ""
Task { planText = await planLine(); sem.signal() }
sem.wait()

let t0 = Date()
let model = try MLModel(contentsOf: url, configuration: cfg)
let load = Date().timeIntervalSince(t0)
let inDesc = model.modelDescription.inputDescriptionsByName["x"]!.multiArrayConstraint!
let x = try MLMultiArray(shape: inDesc.shape, dataType: .float16)
let n = x.count
x.withUnsafeMutableBytes { p, _ in
    let h = p.bindMemory(to: Float16.self)
    for i in 0..<n { h[i] = Float16(Float((i * 7919) % 13) * 0.05 - 0.3) }
}
let input = try MLDictionaryFeatureProvider(dictionary: ["x": x])
for _ in 0..<5 { _ = try model.prediction(from: input) } // the first calls compile for the unit
let limit = Double(args[3]) ?? 3
var times: [Double] = []
let t1 = Date()
var out: MLMultiArray? = nil
while Date().timeIntervalSince(t1) < limit || times.count < 5 {
    let a = Date()
    let r = try model.prediction(from: input)
    times.append(Date().timeIntervalSince(a))
    out = r.featureValue(for: "y")?.multiArrayValue
}
times.sort()
let med = times[times.count / 2] * 1000
let best = times[0] * 1000
// Output: raw fp16 (the model's output may be fp16 or fp32; both written as fp16).
var y = [Float16](repeating: 0, count: out!.count)
for i in 0..<y.count { y[i] = Float16(out![i].floatValue) }
let bin = url.deletingLastPathComponent().appendingPathComponent("\(name).\(units).bin")
try y.withUnsafeBytes { try Data($0).write(to: bin) }
var cmp = ""
if args.count > 4, let ref = try? Data(contentsOf: URL(fileURLWithPath: args[4])) {
    let r = ref.withUnsafeBytes { Array($0.bindMemory(to: Float16.self)) }
    var maxd: Float = 0
    var same = 0
    for i in 0..<min(r.count, y.count) {
        if r[i].bitPattern == y[i].bitPattern { same += 1 }
        maxd = max(maxd, abs(Float(r[i]) - Float(y[i])))
    }
    cmp = String(format: " vs-cpu: %.1f%% same bits, max diff %.4g", 100 * Double(same) / Double(y.count), maxd)
}
print("\(name) units=\(units) load=\(String(format: "%.2f", load))s median=\(String(format: "%.3f", med))ms best=\(String(format: "%.3f", best))ms n=\(times.count) \(planText)\(cmp)")
