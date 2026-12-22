"""The PlayStation button art, as SVG: our own drawings, in the places of the game's button font and of the vocals
tutorial's three controller pictures."""
DEFS = '''<defs>
<radialGradient id="disc" cx=".5" cy=".35" r=".75"><stop offset="0" stop-color="#5a5c64"/><stop offset=".55" stop-color="#2b2c32"/><stop offset="1" stop-color="#111216"/></radialGradient>
<linearGradient id="key" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#6a6c74"/><stop offset=".5" stop-color="#34353b"/><stop offset="1" stop-color="#17181c"/></linearGradient>
<linearGradient id="silver" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f4f4f4"/><stop offset="1" stop-color="#7d7d80"/></linearGradient>
<linearGradient id="body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#c3c9d2"/></linearGradient>
</defs>'''
FONT = "font-family='Arial Narrow,Helvetica Neue,Arial' font-weight='700' text-anchor='middle'"
COLOUR = {'triangle': '#4fe0b0', 'square': '#f28ccb', 'circle': '#ff6470', 'cross': '#86b4ff'}

def svg(w, h, body): return f"<svg xmlns='http://www.w3.org/2000/svg' width='{w*4}' height='{h*4}' viewBox='0 0 {w} {h}'>{DEFS}{body}</svg>"

def label(x, y, size, text, width=None, fill='#ffffff', edge=3.0):
    fit = f" textLength='{width}' lengthAdjust='spacingAndGlyphs'" if width else ''
    return (f"<text x='{x}' y='{y}' {FONT} font-size='{size}'{fit} stroke='#101014' stroke-width='{edge}' stroke-linejoin='round' fill='#101014'>{text}</text>"
            f"<text x='{x}' y='{y}' {FONT} font-size='{size}'{fit} fill='{fill}'>{text}</text>")

def symbol(kind, x, y, r, w):
    c = COLOUR[kind]; s = f"fill='none' stroke='{c}' stroke-width='{w}' stroke-linejoin='round' stroke-linecap='round'"
    if kind == 'circle': return f"<circle cx='{x}' cy='{y}' r='{r}' {s}/>"
    if kind == 'cross': d = r * .86; return f"<path d='M{x-d} {y-d}L{x+d} {y+d}M{x+d} {y-d}L{x-d} {y+d}' {s}/>"
    if kind == 'square': d = r * .88; return f"<rect x='{x-d}' y='{y-d}' width='{2*d}' height='{2*d}' {s}/>"
    return f"<path d='M{x} {y-r*1.1}L{x+r*1.08} {y+r*.74}L{x-r*1.08} {y+r*.74}Z' {s}/>"

def face(kind):  # 48 x 48
    return (f"<circle cx='24' cy='24' r='21.5' fill='url(#disc)' stroke='#08080a' stroke-width='2.5'/>"
            f"<circle cx='24' cy='24' r='19.6' fill='none' stroke='#8d9099' stroke-opacity='.55' stroke-width='1'/>" + symbol(kind, 24, 24, 10.5, 3.8))

def shoulder(text, trigger, w, h):  # L1 R1: a flat key; L2 R2: a taller one, round below
    m = 1.8
    if trigger: path = f"M{m+5} {m}H{w-m-5}Q{w-m} {m} {w-m} {m+6}V{h*.58}Q{w-m} {h-m} {w/2} {h-m}Q{m} {h-m} {m} {h*.58}V{m+6}Q{m} {m} {m+5} {m}Z"
    else: path = f"M{m+12} {m+5}H{w-m-12}Q{w-m} {m+5} {w-m} {h*.55}V{h-m-9}Q{w-m} {h-m-4} {w-m-6} {h-m-4}H{m+6}Q{m} {h-m-4} {m} {h-m-9}V{h*.55}Q{m} {m+5} {m+12} {m+5}Z"
    return f"<path d='{path}' fill='url(#key)' stroke='#08080a' stroke-width='2.5'/>" + label(w / 2, h * .5 + (9.5 if trigger else 12), 30, text)

def options():  # 69 x 53: START
    return ("<circle cx='34.5' cy='26.5' r='23.5' fill='url(#disc)' stroke='#08080a' stroke-width='2.5'/>"
            "<path d='M27 11.5H42M27 15H42' stroke='#c9ccd4' stroke-width='1.8' stroke-linecap='round'/>" + label(34.5, 34, 20, 'OPTIONS', 60, edge=3.4))

def touchpad():  # 58 x 53: BACK, the touch pad's click
    return ("<path d='M8 3H50Q56 3 55 9L51.5 42Q50.8 49 44 49H14Q7.2 49 6.5 42L3 9Q2 3 8 3Z' fill='url(#key)' stroke='#08080a' stroke-width='2.5'/>"
            "<path d='M9 5.5H49' stroke='#a9acb5' stroke-opacity='.6' stroke-width='1.2'/>" + label(29, 24, 17, 'TOUCH', 43) + label(29, 41, 17, 'PAD', 28))

def guitar_dpad():  # 44 x 39: the guitar's BACK
    return (label(22, 12.5, 14, 'D-PAD', 38, edge=2.6) +
            "<path d='M17.5 15.5H26.5V21.5H35V30.5H26.5V37H17.5V30.5H9V21.5H17.5Z' fill='#55575f' stroke='#08080a' stroke-width='2' stroke-linejoin='round'/>"
            "<path d='M10.5 23H17.5V29H10.5ZM26.5 23H33.5V29H26.5Z' fill='#ffffff'/>")

def guitar_knob():  # 50 x 39: the guitar's START, its knob pressed in
    return (label(25, 12.5, 14, 'KNOB', 36, edge=2.6) +
            "<circle cx='25' cy='26.5' r='10.5' fill='url(#silver)' stroke='#08080a' stroke-width='2'/><circle cx='25' cy='26.5' r='6.3' fill='#3a3b41'/>"
            "<path d='M25 22.6V28.4M22.2 26.2L25 29.2L27.8 26.2' fill='none' stroke='#fff' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'/>")

# glyph number in the font -> its drawing at the glyph's own size
GLYPHS = {18: lambda w, h: face('triangle'), 19: lambda w, h: face('square'), 20: lambda w, h: face('circle'), 21: lambda w, h: face('cross'),
          22: lambda w, h: shoulder('L1', False, w, h), 23: lambda w, h: shoulder('R1', False, w, h),
          24: lambda w, h: shoulder('L2', True, w, h), 25: lambda w, h: shoulder('R2', True, w, h),
          7: lambda w, h: touchpad(), 8: lambda w, h: options(), 32: lambda w, h: guitar_dpad(), 33: lambda w, h: guitar_knob()}

def arrow(x, y, turn): return (f"<g transform='translate({x} {y}) rotate({turn})'><path d='M0 0L-20 -17V-8H-46V8H-20V17Z' fill='#fff' stroke='#4b6a74' stroke-width='6' stroke-opacity='.5'/>"
                               "<path d='M0 0L-20 -17V-8H-46V8H-20V17Z' fill='#fff' stroke='#1a1c20' stroke-width='2'/></g>")

def controller():  # 512 x 512, the drawing in its upper part as the original's
    b = ("<path d='M118 62Q92 66 84 100L58 236Q46 304 82 316Q108 322 126 292L156 244H356L386 292Q404 322 430 316Q466 304 454 236L428 100Q420 66 394 62L340 56H172Z' fill='url(#body)' stroke='#0c0d10' stroke-width='5' stroke-linejoin='round'/>"
         "<path d='M150 176Q170 150 196 156H316Q342 150 362 176L352 236Q330 252 306 226H206Q182 252 160 236Z' fill='#1b1c21' stroke='#0c0d10' stroke-width='2'/>"
         "<path d='M184 60H328L318 142Q316 150 306 150H206Q196 150 194 142Z' fill='#f7f8fa' stroke='#7f858f' stroke-width='2.5'/>"
         "<path d='M186 64L195 140M326 64L317 140' stroke='#5aa9ff' stroke-width='3.5' stroke-linecap='round'/>"
         "<rect x='163' y='72' width='8' height='18' rx='4' fill='#8d939d'/><rect x='341' y='72' width='8' height='18' rx='4' fill='#8d939d'/>")
    for x in (198, 314): b += f"<circle cx='{x}' cy='198' r='31' fill='#0e0f12'/><circle cx='{x}' cy='196' r='24' fill='url(#disc)' stroke='#5b5e66' stroke-width='2'/><circle cx='{x}' cy='196' r='15' fill='#24252a'/>"
    b += "<path d='M121 92H139V110L130 119L121 110ZM121 154H139V136L130 127L121 136ZM99 114H117L126 123L117 132H99ZM161 114H143L134 123L143 132H161Z' fill='#eef0f3' stroke='#6d737d' stroke-width='2' stroke-linejoin='round'/>"
    for k, x, y in (('triangle', 382, 95), ('circle', 410, 123), ('cross', 382, 151), ('square', 354, 123)):
        b += f"<circle cx='{x}' cy='{y}' r='14.5' fill='url(#disc)' stroke='#0c0d10' stroke-width='2'/>" + symbol(k, x, y, 6.6, 2.7)
    return b + arrow(382, 78, 90) + arrow(382, 168, -90) + arrow(427, 123, 180) + arrow(337, 123, 0)
