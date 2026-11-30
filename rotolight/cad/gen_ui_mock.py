#!/usr/bin/env python3
# Gera o mockup da tela touch S3 (tema escuro PCDF) nos 3 estados.
# Espelha o layout de firmware/rotolight_s3/rotolight_s3.ino (desenhaUI).
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
BRAS = os.path.join(HERE, "assets", "brasao_pcdf.png")

# ---- paleta (mesmos valores do firmware) ----
C_BG0=(13,24,38); C_BG1=(9,16,27); C_H0=(31,66,104); C_H1=(10,26,46)
C_ACC=(201,168,76); C_ACCL=(227,198,120); C_ACCD=(176,140,44)
C_CARD=(22,38,57); C_CARDT=(30,50,74); C_BORD=(42,64,92)
C_TXT=(234,241,248); C_SUB=(158,178,200); C_SUCC=(46,204,113); C_GREY=(96,112,130)
C_VM=(235,85,70); C_AZ=(56,124,214); C_BR=(236,240,241); C_GCHIP=(120,134,150)
CAR=(24,44,68); WIN=(16,32,52); RIM=(40,62,90)

def font(sz, bold=False):
    paths = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    ]
    for p in paths:
        if os.path.exists(p):
            return ImageFont.truetype(p, sz)
    return ImageFont.load_default()

F_TIT=font(21,True); F_SUB=font(12); F_ST=font(18,True)
F_CT=font(16,True); F_CS=font(12); F_BTN=font(16,True); F_FT=font(11)

def vgrad(dr, x, y, w, h, c1, c2):
    for i in range(h):
        t = i/(h-1) if h>1 else 0
        col = tuple(round(c1[k]+(c2[k]-c1[k])*t) for k in range(3))
        dr.line([(x,y+i),(x+w,y+i)], fill=col)

def viatura(dr, ox, oy):
    dr.ellipse([ox+20-7,oy-7,ox+20+7,oy+7], fill=C_BG1, outline=RIM)
    dr.ellipse([ox+92-7,oy-7,ox+92+7,oy+7], fill=C_BG1, outline=RIM)
    dr.rounded_rectangle([ox+2,oy-17,ox+110,oy-3], radius=5, fill=CAR)
    dr.polygon([(ox+28,oy-17),(ox+40,oy-31),(ox+74,oy-31),(ox+86,oy-17)], fill=CAR)
    dr.polygon([(ox+34,oy-18),(ox+43,oy-29),(ox+55,oy-18)], fill=WIN)
    dr.polygon([(ox+59,oy-18),(ox+71,oy-29),(ox+80,oy-18)], fill=WIN)
    dr.rounded_rectangle([ox+47,oy-35,ox+58,oy-31], radius=1, fill=C_AZ)
    dr.rounded_rectangle([ox+58,oy-35,ox+69,oy-31], radius=1, fill=C_VM)

def panel(ligado, modo):   # modo: 0 VM, 1 AZ|VM, 2 BR
    W,H=320,480
    im=Image.new("RGB",(W,H),C_BG0); dr=ImageDraw.Draw(im)
    vgrad(dr,0,0,W,H,C_BG0,C_BG1)
    # cabeçalho
    vgrad(dr,0,0,W,66,C_H0,C_H1)
    viatura(dr,192,56)
    dr.line([(0,66),(W,66)], fill=C_ACC); dr.line([(0,67),(W,67)], fill=C_ACCD)
    # brasão em chip branco
    dr.rounded_rectangle([14,9,54,57], radius=6, fill=(255,255,255))
    br=Image.open(BRAS).convert("RGB"); bh=44; bw=round(br.width*bh/br.height)
    br=br.resize((bw,bh),Image.LANCZOS); im.paste(br,(34-bw//2,33-bh//2))
    dr.text((62,24),"ROTOLIGHT",font=F_TIT,fill=(255,255,255),anchor="lm")
    dr.text((62,48),"Controle da barra de sinalizacao",font=F_SUB,fill=C_ACCL,anchor="lm")
    # status
    dr.rounded_rectangle([12,82,308,130], radius=10, fill=C_CARD, outline=C_BORD)
    dr.rounded_rectangle([12,82,20,130], radius=4, fill=C_SUCC if ligado else C_GREY)
    mtit=["VERMELHO","AZUL | VERMELHO","BRANCO"]
    msub=["pisca - flash triplo","metades alternando","aceso fixo"]
    dr.text((34,98),"LIGADA" if ligado else "DESLIGADA",font=F_ST,
            fill=C_TXT if ligado else C_SUB, anchor="lm")
    dr.text((34,117), ("Modo: "+mtit[modo]) if ligado else "Toque num modo para ligar",
            font=F_CS, fill=C_SUB, anchor="lm")
    # cartões
    ys=[138,226,314]
    for i,y in enumerate(ys):
        x,w,h=12,296,80; at = ligado and modo==i
        dr.rounded_rectangle([x,y,x+w,y+h], radius=14, fill=C_CARDT if at else C_CARD)
        if at:
            dr.rounded_rectangle([x-1,y-1,x+w+1,y+h+1], radius=15, outline=C_ACCD)
            dr.rounded_rectangle([x,y,x+w,y+h], radius=14, outline=C_ACC)
            dr.rounded_rectangle([x+1,y+1,x+w-1,y+h-1], radius=13, outline=C_ACC)
        else:
            dr.rounded_rectangle([x,y,x+w,y+h], radius=14, outline=C_BORD)
        cx,cy=x+34,y+40
        dr.ellipse([cx-21,cy-21,cx+21,cy+21], fill=C_CARDT if at else C_CARD)
        if i==1:
            dr.pieslice([cx-18,cy-18,cx+18,cy+18], 90, 270, fill=C_AZ)
            dr.pieslice([cx-18,cy-18,cx+18,cy+18], 270, 450, fill=C_VM)
        else:
            dr.ellipse([cx-18,cy-18,cx+18,cy+18], fill=C_VM if i==0 else C_BR)
        dr.ellipse([cx-18,cy-18,cx+18,cy+18], outline=C_GCHIP)
        dr.text((x+66,y+30), mtit[i], font=F_CT, fill=C_TXT, anchor="lm")
        dr.text((x+66,y+54), msub[i], font=F_CS, fill=C_SUB, anchor="lm")
        if at:
            ox2=x+w-26
            dr.ellipse([ox2-11,cy-11,ox2+11,cy+11], fill=C_ACC)
            dr.text((ox2,cy),"OK",font=F_FT,fill=C_H1,anchor="mm")
    # botão de ação
    bx,by,bw,bh=40,404,240,48
    dr.rounded_rectangle([bx,by,bx+bw,by+bh], radius=24, fill=C_ACC, outline=C_ACCL)
    dr.rounded_rectangle([bx+1,by+1,bx+bw-1,by+bh-1], radius=23, outline=C_ACCD)
    dr.text((bx+bw//2,by+bh//2), "DESLIGAR BARRA" if ligado else "LIGAR BARRA",
            font=F_BTN, fill=C_H1, anchor="mm")
    dr.text((160,468),"Ferramenta interna - PCDF - 8a DP",font=F_FT,fill=C_GREY,anchor="mm")
    return im

# composição 3 estados
states=[("DESLIGADA",False,0),("LIGADA - VERMELHO",True,0),("LIGADA - AZ|VM",True,1)]
PW,PH=320,480; M=18; TOP=26
CW=M+3*PW+2*M+M  # 18 + panels + gaps
CW=3*PW+4*M      # 960+72=1032
canvas=Image.new("RGB",(CW,PH+TOP+16),(243,244,246)); cd=ImageDraw.Draw(canvas)
for idx,(tit,lig,mo) in enumerate(states):
    px=M+idx*(PW+M)
    p=panel(lig,mo); canvas.paste(p,(px,TOP))
    cd.text((px+PW//2,13),tit,font=font(13,True),fill=(40,40,40),anchor="mm")
out=os.path.join(HERE,"ui_controladora_s3.png")
canvas.save(out)
print("salvo:",out,canvas.size)
