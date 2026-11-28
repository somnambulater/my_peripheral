import time
import serial
from PIL import Image, ImageDraw, ImageFont

PORT = "/dev/ttyUSB0"
BAUD = 115200

WIDTH = 128
HEIGHT = 64
PAGE_COUNT = HEIGHT // 8

FONT_PATH = "/mnt/c/Windows/Fonts/msyh.ttc"
FONT_SIZE = 16
TEXT = "你好 ESP32"

font = ImageFont.truetype(FONT_PATH, FONT_SIZE)

image = Image.new("L", (WIDTH, HEIGHT), 0)
draw = ImageDraw.Draw(image)

bbox = draw.textbbox((0, 0), TEXT, font=font)
text_width = bbox[2] - bbox[0]
text_height = bbox[3] - bbox[1]

if text_width > WIDTH or text_height > HEIGHT:
    raise ValueError("文字超出 OLED 显示范围")

x = (WIDTH - text_width) // 2 - bbox[0]
y = (HEIGHT - text_height) // 2 - bbox[1]

draw.text((x, y), TEXT, font=font, fill=255)

frame = bytearray(WIDTH * PAGE_COUNT)

for pixel_y in range(HEIGHT):
    for pixel_x in range(WIDTH):
        gray = image.getpixel((pixel_x, pixel_y))

        if gray >= 128:
            index = (pixel_y // 8) * WIDTH + pixel_x
            frame[index] |= 1 << (pixel_y % 8)

checksum = sum(frame) & 0xFFFF
packet = (
    bytes([0xAA, 0x55])
    + frame
    + checksum.to_bytes(2, "little")
)

with serial.Serial(PORT, BAUD, timeout=1) as serial_port:
    time.sleep(2)
    written = serial_port.write(packet)
    serial_port.flush()

print(f"文字: {TEXT}")
print(f"文字尺寸: {text_width} × {text_height}")
print(f"已发送: {written} 字节")
print(f"校验和: 0x{checksum:04X}")
