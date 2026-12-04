from pathlib import Path
from PIL import Image,ImageDraw
out=Path(__file__).resolve().parents[1]/'web'/'public'
for size in (192,512):
    image=Image.new('RGB',(size,size),'#122b26');draw=ImageDraw.Draw(image)
    def pts(seq):return [(int(x*size/64),int(y*size/64)) for x,y in seq]
    draw.line(pts([(32,12),(16,18),(16,32),(20,40),(32,52),(44,40),(48,32),(48,18),(32,12)]),fill='#a6cdb0',width=max(2,size*3//64),joint='curve')
    draw.line(pts([(23,32),(29,38),(42,24)]),fill='#a6cdb0',width=max(2,size*3//64),joint='curve')
    image.save(out/f'icon-{size}.png')
