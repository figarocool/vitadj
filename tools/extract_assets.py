from PIL import Image, ImageDraw, ImageFilter, ImageFont
from pathlib import Path
root = Path(__file__).resolve().parents[1]
im = Image.open(root/'assets/reference.png').convert('RGB')
bg = im.copy()
# Preserve the reference controls; reconstruct the chassis under moving parts.
for cx in (124, 785):
    d = ImageDraw.Draw(bg)
    dx = cx-124
    # Erase the whole old arm AND its baked shadow, including the parked stylus.
    arm_patch = bg.copy()
    for y in range(116, 343):
        base = im.getpixel((350, y))
        for x in range(199 + dx, 287 + dx):
            grain = ((x * 17 + y * 23) % 7) - 3
            arm_patch.putpixel((x, y), tuple(max(0, min(255, c + grain)) for c in base))
    mask = Image.new('L', bg.size)
    ImageDraw.Draw(mask).rectangle((207 + dx, 124, 279 + dx, 335), fill=255)
    bg.paste(arm_patch, (0, 0), mask.filter(ImageFilter.GaussianBlur(4)))
    # Keep only the vinyl artwork. The turntable bed, platter rim and shadow
    # are drawn by the renderer so they can scale with Vita and PSP layouts.
    disc = im.crop((cx-97,137,cx+97,331)).convert('RGBA')
    mask=Image.new('L',disc.size); ImageDraw.Draw(mask).ellipse((0,0,193,193),fill=255)
    disc.putalpha(mask)
    # BMP supports no portable alpha: save PNG for extraction, load BMP plus color key.
    flat=Image.new('RGB',disc.size,(255,0,255));flat.paste(disc,mask=mask)
    flat.save(root/f'assets/disc{0 if cx==124 else 1}.bmp')
# Erase the photographed platter bed, its metal rim and parked spindle buttons.
# Extend the neighboring deck finish through the old circular footprint.
for cx, source_x in ((124,244),(785,904)):
    x0,y0=cx-116,118
    patch=bg.crop((x0,y0,cx+116,350))
    for py in range(patch.height):
        base=bg.getpixel((source_x,y0+py))
        for px in range(patch.width):
            grain=((px*17+(py+y0)*23)%5)-2
            patch.putpixel((px,py),tuple(max(0,min(255,c+grain)) for c in base))
    mask=Image.new('L',patch.size)
    ImageDraw.Draw(mask).ellipse((1,1,230,230),fill=255)
    bg.paste(patch,(x0,y0),mask.filter(ImageFilter.GaussianBlur(3)))
# Moving controls must exist ONLY in the renderer, never baked into the panel.
# Reconstruct these rectangles from adjacent bare chassis and retain their lighting.
control_regions = [
    (296, 126, 349, 328), (957, 126, 1010, 328),  # pitch faders
    (356, 123, 406, 335), (619, 123, 669, 335),   # gain knobs / channel faders
    (368, 350, 658, 415),                        # crossfader
    (362, 432, 665, 493),                        # five FX/master knobs and labels
    (358, 483, 668, 583),                        # mixer faders / meters
    (446, 589, 595, 642),                        # master fader
]
for x0, y0, x1, y1 in control_regions:
    for y in range(y0, y1):
        # Sample the bare center seam beside each deck, never another control.
        source_x = (350 if x1 < 512 else 674) if y < 640 else 700
        base = im.getpixel((source_x, y))
        for x in range(x0, x1):
            grain = ((x * 17 + y * 23) % 7) - 3
            bg.putpixel((x, y), tuple(max(0, min(255, c + grain)) for c in base))
# The deck panels in the reference contain a second, static copy of transport
# buttons and pads. Rebuild them from the bare chassis at the bottom of each
# deck, so the compact view is actually clean and the expanded view draws only
# the live controls.
for x0, x1 in ((14, 347), (677, 1010)):
    texture = im.crop((x0, 650, x1, 769))
    for y0, y1 in ((329, 643),):
        patch = texture.resize((x1 - x0, y1 - y0), Image.Resampling.BICUBIC)
        bg.paste(patch, (x0, y0))
# These tiny static pitch buttons have no runtime action; replace them with the
# same bare deck finish found just below them.
for target, source in (((267, 195, 299, 265), (240, 270, 260, 290)),
                       ((926, 195, 958, 265), (906, 270, 926, 290))):
    x0, y0, x1, y1 = target
    patch = im.crop(source).resize((x1 - x0, y1 - y0), Image.Resampling.BICUBIC)
    bg.paste(patch, (x0, y0))
# The center console is also baked into the source. Keep its chassis but remove
# its static logo/buttons; runtime controls are drawn on top when expanded.
center_texture = im.crop((358, 650, 670, 769)).resize((312, 585), Image.Resampling.BICUBIC)
bg.paste(center_texture, (358, 94))
# Remove the sample artist/track captions baked into the source screenshot.
# Their current track names are rendered by the app in the compact and open views.
draw = ImageDraw.Draw(bg)
for x0, x1, source_x in ((14, 347, 244), (677, 1010, 904)):
    for y in range(90, 126):
        base = bg.getpixel((source_x, max(y, 130)))
        for x in range(x0, x1):
            grain = ((x * 17 + y * 23) % 5) - 2
            bg.putpixel((x, y), tuple(max(0, min(255, c + grain)) for c in base))

# The reference image contains a PC window titlebar, clock and close/maximize
# buttons. Vita/PSP are fullscreen, so reconstruct the top fascia without them.
ImageDraw.Draw(bg).rectangle((0, 0, 1023, 17), fill=(9, 17, 23))
ImageDraw.Draw(bg).rectangle((14, 19, 1011, 88), fill=(9, 17, 23))
bg.save(root/'assets/panel.bmp')

# LiveArea icon from the same platter artwork used in the in-app decks.
icon = Image.new('RGB', (128, 128), (31, 34, 35))
record = im.crop((27, 137, 221, 331)).resize((112, 112), Image.Resampling.LANCZOS)
record_mask = Image.new('L', record.size)
ImageDraw.Draw(record_mask).ellipse((0, 0, 111, 111), fill=255)
icon.paste(record, (8, 5), record_mask)
draw_icon = ImageDraw.Draw(icon)
draw_icon.ellipse((7, 4, 120, 117), outline=(177, 187, 174), width=2)
draw_icon.rounded_rectangle((31, 103, 97, 124), radius=4, fill=(22, 27, 30), outline=(104, 219, 163), width=1)
icon_font = ImageFont.truetype(str(root/'assets/font.ttf'), 12)
draw_icon.text((64, 113), 'VITA DJ', font=icon_font, fill=(236, 240, 226), anchor='mm')
# VitaShell is strict about LiveArea PNG encoding: a true-colour icon can make
# VPK promotion fail with 0x8010113D. Store icon0 as an opaque 8-bit palette PNG.
icon = icon.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
icon.save(root/'assets/icon0.png', optimize=True)
