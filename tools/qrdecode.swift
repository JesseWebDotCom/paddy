// Decodes QR codes with macOS's own detector (CoreImage), an implementation
// independent of web/qr.js. Usage: swift tools/qrdecode.swift dir
// Prints one line per image: index, then the decoded text as JSON.
import Foundation
import CoreImage

let dir = CommandLine.arguments[1]
let n = (try! JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: dir + "/expected.json"))) as! [String]).count
let det = CIDetector(ofType: CIDetectorTypeQRCode, context: nil, options: [CIDetectorAccuracy: CIDetectorAccuracyHigh])!
for i in 0..<n {
    guard let img = CIImage(contentsOf: URL(fileURLWithPath: "\(dir)/\(i).png")) else { print("\(i)\tnull"); continue }
    let feats = det.features(in: img).compactMap { ($0 as? CIQRCodeFeature)?.messageString }
    let data = try! JSONSerialization.data(withJSONObject: [feats.first as Any? ?? NSNull()], options: [])
    print("\(i)\t" + String(data: data, encoding: .utf8)!)
}
