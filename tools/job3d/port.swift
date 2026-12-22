// Passes surfaces between two processes with no window, to find what the app
// host must do to receive them (std.gfx3d.9). Takes the built send.ail as its
// argument, tries several ways of receiving, and prints every return code.
import Darwin
import Foundation
import IOSurface

@_silgen_name("bootstrap_check_in")
func bootstrapCheckIn(_ bootstrap: mach_port_t, _ name: UnsafePointer<CChar>, _ port: UnsafeMutablePointer<mach_port_t>) -> kern_return_t
@_silgen_name("bootstrap_register")
func bootstrapRegister(_ bootstrap: mach_port_t, _ name: UnsafePointer<CChar>, _ port: mach_port_t) -> kern_return_t

func hex(_ code: Int32) -> String { "0x" + String(UInt32(bitPattern: code), radix: 16) }

var bootstrap: mach_port_t = 0
print("task_get_special_port: \(hex(task_get_special_port(mach_task_self_, 4, &bootstrap)))")

func status(_ port: mach_port_t) {
    var info = [Int32](repeating: 0, count: 10)
    var count: mach_msg_type_number_t = 10
    // MACH_PORT_RECEIVE_STATUS is 2; words 3 and 4 are the queue's limit and length.
    let kr = info.withUnsafeMutableBufferPointer { mach_port_get_attributes(mach_task_self_, port, 2, $0.baseAddress!, &count) }
    print("  port status \(hex(kr)): queue limit \(info[3]), queued \(info[4])")
}

/// Takes one message with no dispatch source; false when there is none.
func take(_ port: mach_port_t, wait: mach_msg_timeout_t) -> Bool {
    let buffer = UnsafeMutableRawPointer.allocate(byteCount: 1024, alignment: 8)
    defer { buffer.deallocate() }
    buffer.initializeMemory(as: UInt8.self, repeating: 0, count: 1024)
    let header = buffer.bindMemory(to: mach_msg_header_t.self, capacity: 1)
    // MACH_RCV_MSG 2, MACH_RCV_TIMEOUT 0x100.
    let kr = mach_msg(header, 0x102, 0, 1024, port, wait, 0)
    if kr != KERN_SUCCESS {
        print("  mach_msg receive: \(hex(kr))")
        return false
    }
    let size = buffer.load(fromByteOffset: 4, as: UInt32.self)
    let number = buffer.load(fromByteOffset: 20, as: UInt32.self)
    let surface = buffer.load(fromByteOffset: 28, as: UInt32.self)
    let found = IOSurfaceLookupFromMachPort(surface) != nil
    print("  received: size \(size), surface \(number), port \(surface), looked up \(found)")
    return true
}

func send(_ name: String) {
    let sender = Process()
    sender.executableURL = URL(fileURLWithPath: CommandLine.arguments[1])
    sender.arguments = [name]
    do {
        try sender.run()
        sender.waitUntilExit()
        print("  sender exit \(sender.terminationStatus)")
    } catch {
        print("  cannot run the sender: \(error)")
    }
}

func trial(_ title: String, make: (String) -> mach_port_t, limit: Int32?, source: Bool) {
    print(title)
    let name = "us.voltare.ail.porttest.\(getpid()).\(title.hashValue & 0xffffff)"
    let port = make(name)
    if port == 0 { return }
    if var value = limit {
        // MACH_PORT_LIMITS_INFO is 1.
        print("  set queue limit \(value): \(hex(mach_port_set_attributes(mach_task_self_, port, 1, &value, 1)))")
    }
    status(port)
    var taken = 0
    var reader: DispatchSourceMachReceive?
    let queue = DispatchQueue(label: "porttest")
    if source {
        let made = DispatchSource.makeMachReceiveSource(port: port, queue: queue)
        made.setEventHandler { if take(port, wait: 0) { taken += 1 } }
        made.resume()
        reader = made
    }
    send(name)
    if source {
        Thread.sleep(forTimeInterval: 1)
        queue.sync { print("  taken by the dispatch source: \(taken)") }
        reader?.cancel()
    } else {
        status(port)
        while take(port, wait: 500) {}
    }
}

func checkIn(_ name: String) -> mach_port_t {
    var port: mach_port_t = 0
    let kr = name.withCString { bootstrapCheckIn(bootstrap, $0, &port) }
    print("  bootstrap_check_in: \(hex(kr)), port \(port)")
    return kr == KERN_SUCCESS ? port : 0
}

func register(_ name: String) -> mach_port_t {
    var port: mach_port_t = 0
    // MACH_PORT_RIGHT_RECEIVE is 1, MACH_MSG_TYPE_MAKE_SEND 20.
    print("  mach_port_allocate: \(hex(mach_port_allocate(mach_task_self_, 1, &port)))")
    print("  mach_port_insert_right: \(hex(mach_port_insert_right(mach_task_self_, port, port, 20)))")
    let kr = name.withCString { bootstrapRegister(bootstrap, $0, port) }
    print("  bootstrap_register: \(hex(kr))")
    return kr == KERN_SUCCESS ? port : 0
}

trial("check-in, as it comes", make: checkIn, limit: nil, source: false)
trial("check-in, queue limit 16", make: checkIn, limit: 16, source: false)
trial("check-in, queue limit 16, dispatch source", make: checkIn, limit: 16, source: true)
trial("own port registered, queue limit 16", make: register, limit: 16, source: false)
