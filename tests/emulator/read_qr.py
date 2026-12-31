"""Prints the text of the QR code in a screenshot, as a phone would read it.

usage: read_qr.py IMAGE
"""

import sys

import cv2

text, _, _ = cv2.QRCodeDetector().detectAndDecode(cv2.imread(sys.argv[1]))
if not text:
    sys.exit("no QR code found")
print(text)
