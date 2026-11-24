import CoreBluetooth
import SwiftUI

@main
struct ThroatCalibrationApp: App {
    @StateObject private var radio = CalibrationRadio()

    var body: some Scene {
        WindowGroup {
            NavigationStack {
                List {
                    if radio.connected {
                        Section("板端状态") {
                            Text(radio.prompt).font(.headline)
                            if !radio.previous.isEmpty {
                                Text(radio.previous).foregroundStyle(.secondary)
                            }
                        }
                        Section {
                            if radio.canStart {
                                Button("开始校准", action: { radio.send("START") })
                            }
                            if radio.canResume {
                                Button("继续校准", action: { radio.send("GO") })
                            }
                            if radio.enrolling {
                                Button("取消本轮校准", action: { radio.send("CANCEL") })
                            }
                            Button("刷新状态", action: { radio.send("STATUS") })
                            Button("断开连接", action: radio.disconnect)
                        }
                    } else {
                        Section {
                            Text(radio.prompt)
                            Button("扫描附近的实验板", action: radio.scan)
                            ForEach(radio.devices, id: \.identifier) { device in
                                Button("连接 " + (device.name ?? "ClimbLink Throat") + " · " + String(device.identifier.uuidString.suffix(4))) {
                                    radio.connect(device)
                                }
                            }
                        }
                    }
                }
                .navigationTitle("喉部校准")
            }
        }
    }
}

final class CalibrationRadio: NSObject, ObservableObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    private let service = CBUUID(string: "6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
    private let rx = CBUUID(string: "6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
    private let tx = CBUUID(string: "6E400003-B5A3-F393-E0A9-E50E24DCCA9E")
    private var central: CBCentralManager!
    private var board: CBPeripheral?
    private var writer: CBCharacteristic?
    private var bytes = Data()

    @Published private(set) var devices: [CBPeripheral] = []
    @Published private(set) var connected = false
    @Published private(set) var prompt = "等待蓝牙"
    @Published private(set) var previous = ""
    @Published private(set) var canStart = false
    @Published private(set) var canResume = false
    @Published private(set) var enrolling = false

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: .main)
    }
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        if central.state == .poweredOn { scan() }
        else {
            reset()
            prompt = central.state == .unauthorized ? "请在系统设置中允许蓝牙访问" : "请打开蓝牙"
        }
    }
    func scan() {
        guard central.state == .poweredOn, board == nil else { return }
        devices.removeAll()
        prompt = "请给备用实验板供电，然后选择设备"
        central.scanForPeripherals(withServices: [service])
    }
    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral,
                        advertisementData: [String: Any], rssi RSSI: NSNumber) {
        let name = advertisementData[CBAdvertisementDataLocalNameKey] as? String ?? peripheral.name
        guard name == "ClimbLink Throat", !devices.contains(where: { $0.identifier == peripheral.identifier }) else { return }
        devices.append(peripheral)
    }
    func connect(_ device: CBPeripheral) {
        guard board == nil else { return }
        central.stopScan()
        board = device
        devices.removeAll()
        prompt = "正在连接"
        central.connect(device)
    }
    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        peripheral.delegate = self
        peripheral.discoverServices([service])
    }
    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard error == nil, let found = peripheral.services?.first(where: { $0.uuid == service }) else {
            disconnect(); return
        }
        peripheral.discoverCharacteristics([rx, tx], for: found)
    }
    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        writer = service.characteristics?.first(where: { $0.uuid == rx })
        guard error == nil, writer != nil, let reader = service.characteristics?.first(where: { $0.uuid == tx }) else {
            disconnect(); return
        }
        peripheral.setNotifyValue(true, for: reader)
    }
    func peripheral(_ peripheral: CBPeripheral, didUpdateNotificationStateFor characteristic: CBCharacteristic, error: Error?) {
        guard error == nil, characteristic.isNotifying else { disconnect(); return }
        connected = true
        send("STATUS")
    }
    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        guard error == nil, characteristic.uuid == tx, let chunk = characteristic.value else { return }
        bytes.append(chunk)
        while let end = bytes.firstIndex(of: 10) {
            let line = String(decoding: bytes[..<end], as: UTF8.self)
            bytes.removeSubrange(...end)
            if line != prompt { previous = prompt }
            prompt = line
            canStart = line.hasPrefix("NOT Calibrated") || line.hasPrefix("Not calibrated") || line == "START to recalibrate." || line.hasPrefix("Ready.") || line.contains("send START to retry")
            canResume = line.contains("Send GO.")
            enrolling = !canStart && !line.hasPrefix("Error:")
        }
        if bytes.count > 512 { bytes.removeAll(); send("STATUS") }
    }
    func peripheral(_ peripheral: CBPeripheral, didWriteValueFor characteristic: CBCharacteristic, error: Error?) {
        if let error { prompt = error.localizedDescription }
    }
    func send(_ text: String) {
        guard let board, let writer, connected else { return }
        board.writeValue(Data(text.utf8), for: writer, type: .withResponse)
    }
    func disconnect() {
        if let board { central.cancelPeripheralConnection(board) }
    }
    private func reset() {
        board = nil; writer = nil; connected = false
        canStart = false; canResume = false; enrolling = false
        previous = ""; bytes.removeAll(); devices.removeAll()
    }
    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        reset()
        prompt = "设备已断开。可重新扫描，查看板上状态。"
    }
    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        reset()
        prompt = error?.localizedDescription ?? "连接失败，请重新扫描"
    }
}
