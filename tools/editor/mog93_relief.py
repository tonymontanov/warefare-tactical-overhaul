"""Схема высот по собранной поверхности, без объектов и дорог."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont


def render():
    z = np.fromfile("basis/mog93.land.vt", "<f", offset=8).reshape(1024,1024).T-12.02
    levels = [-9,-3,-.01,0,2,6,9,12,16,19]
    colors = ["195369","388a93","84c4b8","f6e8be","edd39c","dbc086",
              "ca995e","ad6e46","774030","53312c"]
    palette = np.array([list(bytes.fromhex(c)) for c in colors])
    dy,dx = np.gradient(z)
    slope = np.clip(1+2.7*dx+3.5*dy,.74,1.2)
    bands = np.floor(z/2)
    line = (np.gradient(bands,axis=0)!=0) | (np.gradient(bands,axis=1)!=0)
    slope[line & (z>0)] *= .82
    rgb = np.stack([np.interp(z,levels,col)*slope for col in palette.T],axis=-1)
    out = Image.fromarray(rgb.clip(0,255).astype('u1'))
    d = ImageDraw.Draw(out)
    ink,white = "#183843","#fff3d4"
    small = ImageFont.truetype("arialbd.ttf",19)
    title = ImageFont.truetype("arialbd.ttf",30)
    d.rectangle((0,0,1024,67),ink)
    d.text((24,16),"МОГАДИШО   /   РЕЛЬЕФ",white,font=title)
    d.text((560,23),"Игровые высоты над морем  ·  шаг 2 м",white,font=small)
    for x,y,name in [(309,266,"Бакара"), (220,905,"Стадион ООН"),
                     (420,730,"Бондере"),(553,262,"К4"),(640,129,"Аэропорт"),
                     (635,550,"Хамар-Джаджаб"), (800,673,"Порт")]:
        label = f"{name}   {z[x,y]:.1f} м".replace(".",",")
        width = small.getlength(label)/2+10
        d.ellipse((y-5,x-5,y+5,x+5),white,ink,2)
        d.rounded_rectangle((y-width,x-43,y+width,x-10),4,ink)
        d.text((y,x-27),label,white,font=small,anchor="mm")
    d.text((25,937),"ИНДИЙСКИЙ ОКЕАН",white,font=title)
    for i,h in enumerate([0,2,6,9,12,16]):
        u = 534+77*i
        d.rectangle((u,937,u+76,953),"#"+colors[levels.index(h)])
        d.text((u+38,974),str(h)+" м",white,font=small,anchor="mm")
    return out


if __name__ == "__main__":
    render().save(Path("docs/framework/research/mog93_relief.png"))
