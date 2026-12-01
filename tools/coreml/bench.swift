// Times one fp16 prediction of a compiled Core ML model on each compute unit. usage: bench MODEL.mlmodelc UNITS(cpu|gpu|ne|all) SECONDS
import CoreML
import Foundation

let args = CommandLine.arguments
let url = URL(fileURLWithPath: args[1])
let cfg = MLModelConfiguration()
switch args[2] {
case "cpu": cfg.computeUnits = .cpuOnly
case "gpu": cfg.computeUnits = .cpuAndGPU
case "ne": cfg.computeUnits = .cpuAndNeuralEngine
default: cfg.computeUnits = .all
}
let t0 = Date()
let model = try MLModel(contentsOf: url, configuration: cfg)
let load = Date().timeIntervalSince(t0)
let x = try MLMultiArray(shape: [1, 1536], dataType: .float16)
for i in 0..<1536 { x[i] = NSNumber(value: Float(i % 7) * 0.1) }
let input = try MLDictionaryFeatureProvider(dictionary: ["x": x])
for _ in 0..<5 { _ = try model.prediction(from: input) }   // warm-up (the first call compiles for the unit)
let limit = Double(args[3]) ?? 5
var n = 0
let t1 = Date()
while Date().timeIntervalSince(t1) < limit { _ = try model.prediction(from: input); n += 1 }
let dt = Date().timeIntervalSince(t1)
print("\(args[1]) units=\(args[2]) load=\(String(format: "%.2f", load))s products/s=\(String(format: "%.1f", Double(n) / dt)) ms=\(String(format: "%.3f", dt / Double(n) * 1000))")
