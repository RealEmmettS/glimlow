// Run from the project root with "swift tools/icons.swift". Only the source
// artwork is required. CI uses the checked-in exports on all three platforms.
import Foundation
import CoreGraphics
import ImageIO
import UniformTypeIdentifiers

let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: "docs/icon-source.png") as CFURL, nil)!
let master = CGImageSourceCreateImageAtIndex(source, 0, nil)!
precondition(master.width == master.height && master.width >= 1024)

func png(_ size: Int, inset: Double = 0, rounded: Bool = true) -> Data {
    let space = CGColorSpace(name: CGColorSpace.sRGB)!
    let ctx = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: 0,
                        space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.interpolationQuality = .high
    ctx.scaleBy(x: Double(size), y: Double(size))
    let bounds = CGRect(x: 0, y: 0, width: 1, height: 1).insetBy(dx: inset, dy: inset)
    if rounded {
        // Smooth corners at every scale, with a transparent macOS Dock margin.
        let path = CGMutablePath()
        for i in 0..<512 {
            let a = 2 * Double.pi * Double(i) / 512
            func curve(_ t: Double) -> Double { copysign(pow(abs(t), 0.39), t) }
            let point = CGPoint(x: bounds.midX + bounds.width * 0.5 * curve(cos(a)),
                                y: bounds.midY + bounds.height * 0.5 * curve(sin(a)))
            if i == 0 { path.move(to: point) } else { path.addLine(to: point) }
        }
        path.closeSubpath()
        ctx.addPath(path)
        ctx.clip()
    }
    ctx.draw(master, in: bounds)
    let data = NSMutableData()
    let destination = CGImageDestinationCreateWithData(data, UTType.png.identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(destination, ctx.makeImage()!, nil)
    precondition(CGImageDestinationFinalize(destination))
    return data as Data
}
func save(_ bytes: Data, _ name: String) throws {
    try bytes.write(to: URL(fileURLWithPath: name), options: .atomic)
}
try save(png(1024, inset: 0.095), "docs/icon-mac.png")
try save(png(256), "docs/icon.png")
try save(png(128), "public/assets/mark.png")
try save(png(180, rounded: false), "public/assets/touch.png")
try save(png(48), "public/assets/favicon.png")

// Windows ICONDIR with one PNG payload per scale.
let sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
var header = Data([0, 0, 1, 0, UInt8(sizes.count), 0])
var payload = Data()
for size in sizes {
    let bitmap = png(size)
    let width = UInt8(truncatingIfNeeded: size)
    header.append(contentsOf: [width, width, 0, 0, 1, 0, 32, 0])
    for field in [bitmap.count, 6 + 16 * sizes.count + payload.count] {
        withUnsafeBytes(of: UInt32(field).littleEndian) { header.append(contentsOf: $0) }
    }
    payload.append(bitmap)
}
try save(header + payload, "src/app.ico")
