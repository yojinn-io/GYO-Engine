// Makes gyo_boot_logo.png, the engine's boot logo (docs/architecture/target/v2/boot-logo-declaration.zh-Hant.md,
// section 4.4), from the user's picture: the light logo on black becomes the logo on transparency (alpha from the
// brightness, so another background shows round it), scaled to kLogoSide, with "GYO ENGINE" below it in BIZ UDPGothic.
// An art tool run by hand on macOS (CoreGraphics and CoreText); the PNG it writes is what the build embeds.
//
//   swift make_boot_logo.swift <source picture> <BIZUDPGothic-Regular.ttf> <output.png>
import CoreGraphics
import CoreText
import Foundation
import ImageIO
import UniformTypeIdentifiers

let kLogoSide = 640           // the logo's width and height in the output, in pixels
let kTextSize: CGFloat = 72   // the caption's point size (one point is one pixel here)
let kTextKern: CGFloat = 14   // extra space between the caption's letters
let kGap = 24                 // between the logo and the caption
let kMargin = 8               // round the whole picture, so filtering at the edges reads transparency

func fail(_ message: String) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(1)
}

let arguments = CommandLine.arguments
guard arguments.count == 4 else { fail("usage: swift make_boot_logo.swift <source> <font.ttf> <output.png>") }
guard let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: arguments[1]) as CFURL, nil),
      let picture = CGImageSourceCreateImageAtIndex(source, 0, nil) else { fail("cannot read \(arguments[1])") }
guard let fontData = try? Data(contentsOf: URL(fileURLWithPath: arguments[2])) as CFData,
      let descriptor = CTFontManagerCreateFontDescriptorFromData(fontData) else { fail("cannot read \(arguments[2])") }
let font = CTFontCreateWithFontDescriptor(descriptor, kTextSize, nil)

// The logo, drawn at its output size into premultiplied RGBA on black (the source's own background).
let space = CGColorSpace(name: CGColorSpace.sRGB)!
let info = CGImageAlphaInfo.premultipliedLast.rawValue
let logoContext = CGContext(data: nil, width: kLogoSide, height: kLogoSide, bitsPerComponent: 8, bytesPerRow: kLogoSide * 4,
                            space: space, bitmapInfo: info)!
logoContext.interpolationQuality = .high
logoContext.setFillColor(CGColor(red: 0, green: 0, blue: 0, alpha: 1))
logoContext.fill(CGRect(x: 0, y: 0, width: kLogoSide, height: kLogoSide))
logoContext.draw(picture, in: CGRect(x: 0, y: 0, width: kLogoSide, height: kLogoSide))
let pixels = logoContext.data!.bindMemory(to: UInt8.self, capacity: kLogoSide * kLogoSide * 4)
let count = kLogoSide * kLogoSide

// The logo's own colour: the brightness of its brightest pixels (the 99th percentile) is full coverage.
func luma(_ i: Int) -> Double {
    0.2126 * Double(pixels[i * 4]) + 0.7152 * Double(pixels[i * 4 + 1]) + 0.0722 * Double(pixels[i * 4 + 2])
}
var lumas = (0..<count).map(luma).sorted()
let full = max(lumas[Int(Double(count - 1) * 0.99)], 1)
lumas = []
var ink = (r: 0.0, g: 0.0, b: 0.0, n: 0.0)
for i in 0..<count where luma(i) >= full * 0.95 {
    ink.r += Double(pixels[i * 4]); ink.g += Double(pixels[i * 4 + 1]); ink.b += Double(pixels[i * 4 + 2]); ink.n += 1
}
// On black, a pixel is already its colour times its coverage: the coverage becomes alpha and the bytes stay
// premultiplied (each channel no more than alpha).
for i in 0..<count {
    let alpha = UInt8(min(255.0, (luma(i) / full * 255.0).rounded()))
    pixels[i * 4 + 3] = alpha
    for c in 0..<3 { pixels[i * 4 + c] = min(pixels[i * 4 + c], alpha) }
}
let logo = logoContext.makeImage()!

// The caption in the logo's colour.
let inkColor = CGColor(red: ink.r / ink.n / 255, green: ink.g / ink.n / 255, blue: ink.b / ink.n / 255, alpha: 1)
let attributes: [NSAttributedString.Key: Any] = [
    NSAttributedString.Key(kCTFontAttributeName as String): font,
    NSAttributedString.Key(kCTForegroundColorAttributeName as String): inkColor,
    NSAttributedString.Key(kCTKernAttributeName as String): kTextKern,
]
let line = CTLineCreateWithAttributedString(NSAttributedString(string: "GYO ENGINE", attributes: attributes))
let ink_bounds = CTLineGetImageBounds(line, nil)
let textWidth = Int(ink_bounds.width.rounded(.up))
let textHeight = Int(ink_bounds.height.rounded(.up))

let width = max(kLogoSide, textWidth) + 2 * kMargin
let height = kLogoSide + kGap + textHeight + 2 * kMargin
let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                        space: space, bitmapInfo: info)!
context.clear(CGRect(x: 0, y: 0, width: width, height: height))
// CoreGraphics has y up: the caption at the bottom, the logo above it.
context.draw(logo, in: CGRect(x: (width - kLogoSide) / 2, y: kMargin + textHeight + kGap, width: kLogoSide, height: kLogoSide))
context.textPosition = CGPoint(x: (CGFloat(width) - ink_bounds.width) / 2 - ink_bounds.minX, y: CGFloat(kMargin) - ink_bounds.minY)
CTLineDraw(line, context)

let output = URL(fileURLWithPath: arguments[3])
guard let destination = CGImageDestinationCreateWithURL(output as CFURL, UTType.png.identifier as CFString, 1, nil) else {
    fail("cannot write \(arguments[3])")
}
CGImageDestinationAddImage(destination, context.makeImage()!, nil)
guard CGImageDestinationFinalize(destination) else { fail("cannot write \(arguments[3])") }
print("wrote \(arguments[3]): \(width) x \(height)")
