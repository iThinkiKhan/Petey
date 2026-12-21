"""Decode the actual rendered firmware QR, not a separately generated fixture."""
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'.host'))
import zxingcpp
from PIL import Image
result=zxingcpp.read_barcode(Image.open(root/'evidence/badge-qr.png'))
if result is None or result.text!='https://example.com':
    raise SystemExit('FAIL: rendered badge QR did not decode to the configured website')
print('PASS: actual LVGL badge QR decodes to '+result.text)
