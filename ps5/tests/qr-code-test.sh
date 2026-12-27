#!/bin/bash
# The QR codes (src/qr_code.cpp), on this machine. With swift there, the system's reader must read each one back.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
c++ -std=c++23 -Wall -Isrc ps5/tests/qr-code-test.cpp src/qr_code.cpp -o "$out/test"
"$out/test" "$out"
command -v swift >/dev/null && command -v sips >/dev/null || { echo "no reader here: not read back"; exit 0; }
cat > "$out/read.swift" <<'S'
import CoreImage
import Foundation
let d = CIDetector(ofType: CIDetectorTypeQRCode, context: nil, options: nil)!
for path in CommandLine.arguments.dropFirst() {
  let f = CIImage(contentsOf: URL(fileURLWithPath: path)).map { d.features(in: $0) } ?? []
  print((f.first as? CIQRCodeFeature)?.messageString ?? "NOT READ")
}
S
for i in 0 1 2 3 4; do sips -s format png "$out/$i.pgm" --out "$out/$i.png" >/dev/null; done
swift "$out/read.swift" "$out"/{0,1,2,3,4}.png > "$out/read"
diff "$out/texts" "$out/read" && echo "qr code: all read back"
