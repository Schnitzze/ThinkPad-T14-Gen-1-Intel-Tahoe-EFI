// When a Bluetooth headset connects, macOS makes its mic the default input and drops the headset to phone quality.
// For 15 s after a Bluetooth input appears, this puts the internal mic back. A later manual choice is left alone.
import CoreAudio
import Foundation
typealias ID = AudioObjectID
let sys = ID(kAudioObjectSystemObject)
func ad(_ s: AudioObjectPropertySelector, _ c: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> AudioObjectPropertyAddress { .init(mSelector: s, mScope: c, mElement: 0) }
func u32(_ o: ID, _ s: AudioObjectPropertySelector) -> UInt32 { var a = ad(s), v: UInt32 = 0, z = UInt32(4); AudioObjectGetPropertyData(o, &a, 0, nil, &z, &v); return v }
func name(_ o: ID) -> String { var a = ad(kAudioObjectPropertyName), n: Unmanaged<CFString>?, z = UInt32(8); return AudioObjectGetPropertyData(o, &a, 0, nil, &z, &n) == noErr ? (n?.takeRetainedValue() as String? ?? "") : "" }
func inputs() -> [ID] {
  var a = ad(kAudioHardwarePropertyDevices), z: UInt32 = 0; AudioObjectGetPropertyDataSize(sys, &a, 0, nil, &z)
  var d = [ID](repeating: 0, count: Int(z) / 4); AudioObjectGetPropertyData(sys, &a, 0, nil, &z, &d)
  return d.filter { var s = ad(kAudioDevicePropertyStreams, kAudioObjectPropertyScopeInput), n: UInt32 = 0; AudioObjectGetPropertyDataSize($0, &s, 0, nil, &n); return n > 0 }
}
func isBT(_ d: ID) -> Bool { let t = u32(d, kAudioDevicePropertyTransportType); return t == kAudioDeviceTransportTypeBluetooth || t == kAudioDeviceTransportTypeBluetoothLE }
func fix() {
  guard Date() < until, isBT(u32(sys, kAudioHardwarePropertyDefaultInputDevice)), var mic = inputs().first(where: { name($0).hasPrefix("Internal Microphone") }) else { return }
  var a = ad(kAudioHardwarePropertyDefaultInputDevice); let r = AudioObjectSetPropertyData(sys, &a, 0, nil, 4, &mic)
  print(Date(), "Bluetooth mic was default, internal mic set, result", r); fflush(stdout)
}
var known = Set(inputs().filter(isBT)); var until = Date().addingTimeInterval(15)
var a1 = ad(kAudioHardwarePropertyDevices), a2 = ad(kAudioHardwarePropertyDefaultInputDevice)
AudioObjectAddPropertyListenerBlock(sys, &a1, .main) { _, _ in let now = Set(inputs().filter(isBT)); if !now.subtracting(known).isEmpty { until = Date().addingTimeInterval(15) }; known = now; fix() }
AudioObjectAddPropertyListenerBlock(sys, &a2, .main) { _, _ in fix() }
fix(); dispatchMain()
