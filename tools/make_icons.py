"""Generates FastRoute's UI icons, logo SVGs and Windows .ico files.

    python tools/make_icons.py            # SVGs only
    python tools/make_icons.py --ico      # also rasterize FastRoute.ico / FastRouteDocument.ico (needs Chrome + Pillow)

UI icons: 24 px grid, 1.75 px round strokes. Each icon gets <name>.svg (ink) and <name>_on.svg (orange, used
for the checked state of toggle buttons).
Logo: the speed-gradient "F" with a grey outline, in the spirit of the original QuickRoute "Q".
"""
import io
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', 'resources'))
INK = '#34465A'
ON = '#B8480B'

ICONS = {
    'new': '<path d="M14 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8z"/><path d="M14 3v5h5"/><path d="M12 11.5v6M9 14.5h6"/>',
    'open': '<path d="M3 6.5A1.5 1.5 0 0 1 4.5 5H9l2 2.5h8.5A1.5 1.5 0 0 1 21 9v9.5a1.5 1.5 0 0 1-1.5 1.5h-15A1.5 1.5 0 0 1 3 18.5z"/>',
    'save': '<path d="M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z"/><path d="M17 21v-7H7v7"/><path d="M7 3v4h8"/>',
    'export': '<path d="M12 15V3"/><path d="M7 8l5-5 5 5"/><path d="M5 14v5a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2v-5"/>',
    'undo': '<path d="M9 14L4 9l5-5"/><path d="M4 9h10.5a5.5 5.5 0 0 1 0 11H11"/>',
    'redo': '<path d="M15 14l5-5-5-5"/><path d="M20 9H9.5a5.5 5.5 0 0 0 0 11H13"/>',
    'pointer': '<path d="M5 3.5l6.5 17 2.4-7.1 7.1-2.4z"/>',
    'adjust': '<path d="M4 20c4-2 5-6.5 8-8s5-3 8-8"/><rect x="10" y="10" width="4" height="4" rx="1"/><circle cx="4" cy="20" r="1.4"/><circle cx="20" cy="4" r="1.4"/>',
    'lap': '<path d="M5 21V4"/><path d="M5 4h12l-2.5 4.5L17 13H5"/>',
    'cut': '<circle cx="6" cy="6" r="3"/><circle cx="6" cy="18" r="3"/><path d="M20 4L8.1 15.9M14.5 14.5L20 20M8.1 8.1L12 12"/>',
    'zoom-in': '<circle cx="11" cy="11" r="7"/><path d="M20.5 20.5L16 16M11 8v6M8 11h6"/>',
    'zoom-out': '<circle cx="11" cy="11" r="7"/><path d="M20.5 20.5L16 16M8 11h6"/>',
    'fit': '<path d="M4 9V5a1 1 0 0 1 1-1h4M15 4h4a1 1 0 0 1 1 1v4M20 15v4a1 1 0 0 1-1 1h-4M9 20H5a1 1 0 0 1-1-1v-4"/>',
    'plus': '<path d="M12 5v14M5 12h14"/>',
    'minus': '<path d="M5 12h14"/>',
    'globe': '<circle cx="12" cy="12" r="9"/><path d="M3 12h18"/><path d="M12 3a14 14 0 0 1 0 18a14 14 0 0 1 0-18"/>',
    'fullscreen': '<path d="M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"/>',
    'panel-right': '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M15 4v16"/>',
    'panel-bottom': '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 15h18"/>',
    'help': '<circle cx="12" cy="12" r="9"/><path d="M9.5 9.5a2.5 2.5 0 1 1 3.5 2.3c-.7.3-1 .9-1 1.7"/><path d="M12 17h.01"/>',
    'info': '<circle cx="12" cy="12" r="9"/><path d="M12 11v5"/><path d="M12 8h.01"/>',
    'close': '<path d="M6 6l12 12M18 6L6 18"/>',
    'chevron-down': '<path d="M6 9l6 6 6-6"/>',
    'chevron-up': '<path d="M6 15l6-6 6 6"/>',
    'range': '<rect x="3" y="8" width="18" height="8" rx="2"/><path d="M8 8v8M16 8v8"/>',
    'auto': '<path d="M4 20L15 9"/><path d="M14 3.5v3M12.5 5h3M19 9v3M17.5 10.5h3"/>',
    'line-width': '<path d="M4 6h16" stroke-width="1"/><path d="M4 12h16" stroke-width="2"/><path d="M4 18h16" stroke-width="3.5"/>',
    'mask': '<path d="M4 18c4 0 4-12 8-12s4 12 8 12" stroke-width="5" stroke-opacity="0.28"/><path d="M4 18c4 0 4-12 8-12s4 12 8 12"/>',
    'layers': '<path d="M12 3l9 5-9 5-9-5z"/><path d="M3 13l9 5 9-5"/>',
    'smoothing': '<path d="M3 12c2-4 4-4 6 0s4 4 6 0 4-4 6 0"/>',
    'circle-time': '<circle cx="12" cy="13" r="8"/><path d="M12 9v4l2.5 2.5M10 2h4"/>',
    'image': '<rect x="3" y="4" width="18" height="16" rx="2"/><circle cx="8.5" cy="9.5" r="1.5"/><path d="M21 16l-5-5-9 9"/>',
    'settings': '<path d="M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12"/><circle cx="16" cy="6" r="2"/><circle cx="10" cy="12" r="2"/><circle cx="18" cy="18" r="2"/>',
    'language': '<path d="M4 5h8M8 3v2M6 5c0 4 3 7 6 8M10 5c-.5 3-3 7-6 8"/><path d="M13 21l4-9 4 9M14.5 18h5"/>',
    'clock': '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>',
    'add-session': '<circle cx="9" cy="8" r="3.5"/><path d="M3 20a6 6 0 0 1 12 0"/><path d="M19 8v6M16 11h6"/>',
    'gpx': '<circle cx="6" cy="18" r="2"/><path d="M8 18h7a3 3 0 0 0 0-6H9a3 3 0 0 1 0-6h7"/><path d="M18 3l3 3-3 3"/>',
    'kmz': '<path d="M12 21s-7-6.2-7-11.5a7 7 0 0 1 14 0C19 14.8 12 21 12 21z"/><circle cx="12" cy="9.5" r="2.5"/>',
    'columns': '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M9 4v16M15 4v16"/>',
    'gear': '<path d="M10.43 2.53 L13.57 2.53 L14.41 5.22 L16.11 6.09 L17.59 4.20 L19.80 6.41 L18.50 8.91 L19.09 10.73 L21.47 10.43 L21.47 13.57 L18.78 14.41 L17.91 16.11 L19.80 17.59 L17.59 19.80 L15.09 18.50 L13.27 19.09 L13.57 21.47 L10.43 21.47 L9.59 18.78 L7.89 17.91 L6.41 19.80 L4.20 17.59 L5.50 15.09 L4.91 13.27 L2.53 13.57 L2.53 10.43 L5.22 9.59 L6.09 7.89 L4.20 6.41 L6.41 4.20 L8.91 5.50 L10.73 4.91z"/><circle cx="12" cy="12" r="3"/>',
    'chevron-right': '<path d="M9 6l6 6-6 6"/>',
    'histogram': '<path d="M4 20h16"/><rect x="5" y="12" width="3" height="8"/><rect x="10.5" y="6" width="3" height="14"/><rect x="16" y="9" width="3" height="11"/>',
}


def icon_svg(body, color):
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">'
            f'<g fill="none" stroke="{color}" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">{body}</g></svg>\n')


# ---- Logo ------------------------------------------------------------------------------------
STEM = 'M51 8 H33 Q28 8 27.4 13 L24.6 44 C 24 51, 20 56, 13 55.5'
BAR = 'M26.3 29 H43'
STOPS = ('<stop offset="0" stop-color="#22B84A"/><stop offset="0.38" stop-color="#B9D62C"/>'
         '<stop offset="0.6" stop-color="#F7C70A"/><stop offset="0.8" stop-color="#F28A22"/>'
         '<stop offset="1" stop-color="#E5383B"/>')


def mark_svg(size=64, small=False, outline='#59636F', mono=None):
    wo, wi = (12.8, 10.0) if small else (10.2, 7.6)
    paths = f'<path d="{STEM}"/><path d="{BAR}"/>'
    head = f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 64 64">'
    if mono:
        return (head + f'<g fill="none" stroke="{mono}" stroke-width="{wi + 0.6}" stroke-linecap="round" '
                f'stroke-linejoin="round">{paths}</g></svg>\n')
    return (head + f'<defs><linearGradient id="g" x1="18" y1="6" x2="30" y2="58" gradientUnits="userSpaceOnUse">{STOPS}'
            '</linearGradient></defs><g fill="none" stroke-linecap="round" stroke-linejoin="round">'
            f'<g stroke="{outline}" stroke-width="{wo}">{paths}</g>'
            f'<g stroke="url(#g)" stroke-width="{wi}">{paths}</g></g></svg>\n')


def document_svg(size, small):
    # A page with a folded corner and the F mark on it.
    wo, wi = (13.5, 10.5) if small else (11, 8.2)
    paths = f'<path d="{STEM}"/><path d="{BAR}"/>'
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 64 64">'
            f'<defs><linearGradient id="g" x1="18" y1="6" x2="30" y2="58" gradientUnits="userSpaceOnUse">{STOPS}</linearGradient></defs>'
            '<path d="M10 4.5a2.5 2.5 0 0 1 2.5-2.5H40L54 16v45.5a2.5 2.5 0 0 1-2.5 2.5h-39A2.5 2.5 0 0 1 10 61.5z" fill="#FFFFFF" stroke="#7D8793" stroke-width="2"/>'
            '<path d="M40 2v14h14" fill="none" stroke="#7D8793" stroke-width="2" stroke-linejoin="round"/>'
            '<g transform="translate(17 17) scale(0.62)" fill="none" stroke-linecap="round" stroke-linejoin="round">'
            f'<g stroke="#59636F" stroke-width="{wo}">{paths}</g><g stroke="url(#g)" stroke-width="{wi}">{paths}</g></g></svg>\n')


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)


def chrome():
    for p in (r'C:\Program Files\Google\Chrome\Application\chrome.exe',
              r'C:\Program Files (x86)\Google\Chrome\Application\chrome.exe',
              r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'):
        if os.path.exists(p):
            return p
    sys.exit('Chrome or Edge is needed to rasterize the .ico files')


def rasterize(svg, size, tmp):
    from PIL import Image
    html = os.path.join(tmp, 'r.html')
    png = os.path.join(tmp, 'r.png')
    write(html, f'<!doctype html><html><body style="margin:0;background:transparent">{svg}</body></html>')
    # Render at 4x and downsample for clean antialiasing at small sizes.
    big = size * 4
    svg_big = svg.replace(f'width="{size}" height="{size}"', f'width="{big}" height="{big}"', 1)
    write(html, f'<!doctype html><html><body style="margin:0;background:transparent">{svg_big}</body></html>')
    subprocess.run([chrome(), '--headless=new', '--disable-gpu', '--hide-scrollbars', '--default-background-color=00000000',
                    f'--window-size={big},{big}', f'--screenshot={png}', 'file:///' + html.replace('\\', '/')],
                   check=True, capture_output=True)
    img = Image.open(png).convert('RGBA').crop((0, 0, big, big))
    return img.resize((size, size), Image.LANCZOS)


def write_ico(path, images):
    # PNG-compressed ICO entries (supported since Windows Vista).
    blobs = []
    for img in images:
        b = io.BytesIO()
        img.save(b, format='PNG')
        blobs.append((img.size[0], b.getvalue()))
    out = io.BytesIO()
    out.write(struct.pack('<HHH', 0, 1, len(blobs)))
    offset = 6 + 16 * len(blobs)
    for size, data in blobs:
        dim = 0 if size >= 256 else size
        out.write(struct.pack('<BBBBHHII', dim, dim, 0, 0, 1, 32, len(data), offset))
        offset += len(data)
    for _, data in blobs:
        out.write(data)
    with open(path, 'wb') as f:
        f.write(out.getvalue())


def main():
    for name, body in ICONS.items():
        write(os.path.join(ROOT, 'icons', 'svg', f'{name}.svg'), icon_svg(body, INK))
        write(os.path.join(ROOT, 'icons', 'svg', f'{name}_on.svg'), icon_svg(body, ON))
    write(os.path.join(ROOT, 'logo', 'mark.svg'), mark_svg(64))
    write(os.path.join(ROOT, 'logo', 'mark-small.svg'), mark_svg(64, small=True))
    write(os.path.join(ROOT, 'logo', 'mark-white.svg'), mark_svg(64, mono='#FFFFFF'))
    write(os.path.join(ROOT, 'logo', 'document.svg'), document_svg(64, False))
    print(f'{len(ICONS)} icons and 4 logo files written')
    if '--ico' in sys.argv:
        sizes = [16, 20, 24, 32, 40, 48, 64, 256]
        with tempfile.TemporaryDirectory() as tmp:
            app = [rasterize(mark_svg(s, small=s <= 24), s, tmp) for s in sizes]
            doc = [rasterize(document_svg(s, small=s <= 24), s, tmp) for s in sizes]
        write_ico(os.path.join(ROOT, 'FastRoute.ico'), app)
        write_ico(os.path.join(ROOT, 'FastRouteDocument.ico'), doc)
        print('FastRoute.ico and FastRouteDocument.ico written')


if __name__ == '__main__':
    main()
