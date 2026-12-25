"""Original hand-drawn vector window panels, baked into one shared RGB PNG.
The shop remains opaque: the painted interiors and reflections are authored albedo.
"""
from io import BytesIO

from PIL import Image, ImageDraw

TILE = 128
GUTTER = 8
COLUMNS = 4
SIZE = (TILE * COLUMNS, TILE)


def atlas():
    scale = 3
    sheet = Image.new("RGB", SIZE)
    for style, (top, bottom) in enumerate([
        ("#6f9caa", "#314b60"), ("#637f84", "#404c48"),
        ("#64797d", "#423d39"), ("#758c91", "#523f38"),
    ]):
        tile = Image.new("RGB", (112*scale, 112*scale))
        d = ImageDraw.Draw(tile)
        def rgb(color):
            return tuple(bytes.fromhex(color[1:]))
        for y in range(112 * scale):
            t = y / (112 * scale - 1)
            d.line((0,y,112*scale,y),tuple(round(a*(1-t)+b*t)
                for a,b in zip(rgb(top),rgb(bottom),strict=True)))
        def poly(points, color):
            d.polygon([(x*scale,y*scale) for x,y in points],fill=color)
        def rect(x,y,r,b,color):
            d.rectangle((x*scale,y*scale,r*scale,b*scale),fill=color)
        def ellipse(x,y,r,b,color):
            d.ellipse((x*scale,y*scale,r*scale,b*scale),fill=color)
        if style == 0:
            poly([(0,0),(43,0),(40,48),(33,69),(25,82),(0,91)],"#506976")
            poly([(112,0),(70,0),(74,46),(83,67),(92,80),(112,90)],"#536a77")
            rect(0,92,112,96,"#2b4859")
        elif style == 1:  # stems, display pots and warm flower clusters
            rect(0,96,112,104,"#67564b")
            for x,y,c in [(18,61,"#c78c8e"),(35,48,"#d1b989"),(55,57,"#aa777e"),
                          (78,41,"#d5a2a0"),(94,63,"#d4b791")]:
                poly([(x-2,91),(x+1,y+5),(x+3,87)],"#7a9571")
                poly([(x+1,82),(x+12,70),(x+12,77),(x+5,84)],"#627c68")
                ellipse(x-8,y-5,x+5,y+6,c)
                ellipse(x-3,y-9,x+8,y+3,c)
                ellipse(x-1,y-2,x+3,y+2,"#a9775d")
                poly([(x-6,88),(x+9,88),(x+6,97),(x-3,97)],"#a47b64")
        elif style == 2:  # shelves, tea tins and folded paper
            for y in (57,87):
                rect(0,y,112,y+3,"#988374")
                for x,w,h,c in [(9,12,15,"#8f9a80"),(26,17,10,"#b39572"),
                                (50,11,20,"#897468"),(71,15,12,"#a5856c"),
                                (92,11,16,"#b9a58b")]:
                    rect(x,y-h,x+w,y-1,c)
                    rect(x,y-h+1,x+w,y-h+3,"#c3b49a")
        else:  # café pendant and tables at different heights
            rect(24,0,25,29,"#514e4a")
            rect(83,0,84,35,"#514e4a")
            for x,y in ((24,30),(83,36)):
                poly([(x-2,y-4),(x+2,y-4),(x+12,y+6),(x-12,y+6)],"#dbb07d")
                ellipse(x-8,y+4,x+8,y+8,"#f0c895")
            for x,y in ((26,77),(82,91)):
                rect(x-1,y,x+2,y+18,"#99806b")
                ellipse(x-19,y-5,x+19,y+2,"#a58670")
                rect(x-4,y-11,x+3,y-3,"#d5bd9e")
                ellipse(x+2,y-10,x+7,y-5,"#b9a789")
        # Broken oblique reflection, not a flat rectangle across every pane.
        reflected = Image.new("RGBA",tile.size)
        p = ImageDraw.Draw(reflected)
        for shape, alpha in [
            ([(0,17),(53,0),(76,0),(0,32)],75),
            ([(0,38),(112,5),(112,10),(0,44)],58),
            ([(68,112),(112,97),(112,112)],45),
        ]:
            p.polygon([(x*scale,y*scale) for x,y in shape],fill=(186,218,221,alpha))
        tile = Image.alpha_composite(tile.convert("RGBA"), reflected).convert("RGB")
        tile = tile.resize((112,112), Image.Resampling.LANCZOS)
        x = style * TILE
        # Extend boundary colors into gutters to keep adjacent tiles out of mip levels.
        sheet.paste(tile,(x+GUTTER,GUTTER))
        for side, sx in ((0,x),(111,x+TILE-GUTTER)):
            sheet.paste(tile.crop((side,0,side+1,112)).resize((GUTTER,112)), (sx,GUTTER))
        for sy, dy in ((GUTTER,0),(TILE-GUTTER-1,TILE-GUTTER)):
            sheet.paste(sheet.crop((x,sy,x+TILE,sy+1)).resize((TILE,GUTTER)), (x,dy))
    output = BytesIO()
    sheet.save(output,format="PNG",compress_level=9)
    return output.getvalue()


def window_uv(vertices, styles):
    """Existing procedural glass boxes each append six faces, 36 vertices."""
    if not vertices or len(vertices) != 36*len(styles):
        raise ValueError("Window atlas requires the authored pane box topology")
    for i,style in enumerate(styles):
        pane = vertices[36*i:36*(i+1)]
        x0,y0,_ = map(min,zip(*pane))
        x1,y1,_ = map(max,zip(*pane))
        w,h = x1-x0,y1-y0
        if min(w,h) <= 0:
            raise ValueError("Degenerate pane")
        if not 0 <= style < COLUMNS:
            raise ValueError("Unknown storefront paint style")
        # Positive-z panes face -Z. Reverse only one side so the local
        # storefront design reads left-to-right from either sidewalk.
        reverse = pane[0][2] > 0
        for x,y,_ in pane:
            u = (x-x0)/w
            yield ((style*TILE + GUTTER+.5 + 111*(1-u if reverse else u))/SIZE[0],
                   (GUTTER+.5 + 111*(y1-y)/h)/SIZE[1])
