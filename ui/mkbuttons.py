"""The controller's buttons (ui/buttons: Kenney's Input Prompts, CC0) -> x360/icons.h. ui/mkbuttons.py [preview.png]
ui/mkbuttons.py page <4253fa88.png>: the ones the game's letters have, drawn into a picture of those letters of any size, which gets a row more (one taken out of port.pak by ui/pak.py, which then goes before the one x360/gx.cpp makes).
Each is 42 by 42, as the game's own letters want them. The letters cut out of the white shapes are filled dark and a dark edge goes around, so that they read over the city as well as over a menu.
The order is the one of the enum in rt/over.h; GAME below lists the ones that also stand in the game's letters (x360/gx.cpp, rt/letters.cpp, ui/mktext.py)."""
import sys,os,numpy as np
from PIL import Image,ImageDraw,ImageFilter
N=42; IN=38; DARK=(24,16,34)      # IN: the picture itself, the rest is the edge
NAMES='Y X A B LB RB LT RT LS RS L3 R3 DPAD DUP DDOWN DLEFT DRIGHT DLR DUD BACK START LSLR LSUD LSL LSR LSU LSD RSU RSD RSL RSR RSLR RSUD'.split()
FILES='button_color_y button_color_x button_color_a button_color_b lb rb lt rt stick_l stick_r stick_l_press stick_r_press dpad_round dpad_round_up dpad_round_down dpad_round_left dpad_round_right dpad_round_horizontal dpad_round_vertical button_back_icon button_start_icon stick_l_horizontal stick_l_vertical stick_l_left stick_l_right stick_l_up stick_l_down stick_r_up stick_r_down stick_r_left stick_r_right stick_r_horizontal stick_r_vertical'.split()
here=os.path.dirname(os.path.abspath(__file__))
def make(f,N=N):
    im=Image.open(os.path.join(here,'buttons',f+'.png')).convert('RGBA').crop((16,16,112,112)); big=Image.new('RGBA',(112,112),(0,0,0,0)); big.paste(im,(8,8)); a=big.split()[3]
    out=a.point(lambda v:255 if v<128 else 0); ImageDraw.floodfill(out,(0,0),128); hole=out.point(lambda v:255 if v==255 else 0).filter(ImageFilter.GaussianBlur(.8))      # what the shape closes in
    solid=Image.eval(Image.merge('L',[a]),lambda v:v); solid.paste(255,mask=hole); edge=solid.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(1.2))
    o=Image.new('RGBA',big.size,DARK+(0,)); o.putalpha(edge.point(lambda v:int(v*.85))); fill=Image.new('RGBA',big.size,DARK+(255,)); fill.putalpha(solid); o.alpha_composite(fill); o.alpha_composite(big)
    s=round(112*IN/96*N/42); o=o.convert('RGBa').resize((s,s),Image.LANCZOS).convert('RGBA'); r=Image.new('RGBA',(N,N),(0,0,0,0)); r.alpha_composite(o,((N-s)//2,(N-s)//2)); return r
# The buttons among the game's letters: the letter between tildes that names each (the PSP's own T S X O, then the port's), and its picture. rt/letters.cpp and x360/gx.cpp have the same list.
GAME=[('T','Y'),('S','X'),('X','A'),('O','B')]+list(zip('CDEFGHIJKLMNPQRUVWA','LB RB LT RT LS RS L3 R3 DUP DDOWN DLEFT DRIGHT DLR LSLR LSUD LSL LSR RSU RSD'.split()))
def place(i): return [(213,207),(0,230),(22,230),(44,230)][i] if i<4 else (66+(i-4)*22,230) if i<12 else ((i-12)*22,256)      # on the letters' 256 wide: the PSP's four, the rest of that row, a row of the port's own below
ROWS=280      # how high the letters are with that row
def page(p):      # a picture of the game's first letters, of any size: made 280 high, with every button drawn in
    im=Image.open(p).convert('RGBA'); z=im.width/256; n=round(21*z); o=Image.new('RGBA',(im.width,round(ROWS*z)),(255,255,255,0)); o.paste(im.crop((0,0,im.width,round(256*z)))); o.paste((255,255,255,0),(round(66*z),round(230*z),im.width,round(256*z)))
    for i,(c,k) in enumerate(GAME): x,y=place(i); o.paste(make(FILES[NAMES.index(k)],n),(round(x*z+z/2),round(y*z+z/2)))
    o.save(p); print(len(GAME),'buttons,',n,'pixels each,',o.size)
def main():
    pics=[make(f) for f in FILES]; rows=[]
    for im in pics: a=np.asarray(im).astype(np.uint32); a[a[:,:,3]==0]=0; rows.append('{'+','.join('0x%x'%q for q in (a[:,:,3]<<24|a[:,:,0]<<16|a[:,:,1]<<8|a[:,:,2]).ravel())+'}')
    open(os.path.join(here,'..','x360','icons.h'),'w').write("// the controller's buttons, 42 by 42, A8R8G8B8 (ui/mkbuttons.py makes this file from Kenney's Input Prompts, CC0): %s\nenum { ICONS = %d };\nstatic const u32 kIcons[ICONS][1764] = {\n%s};\n"%(' '.join(NAMES),len(pics),',\n'.join(rows))); print(len(pics),'pictures')
    if len(sys.argv)>1:      # all of them over a menu, over black and over a bright street, at their own size and as small as the hints show them
        Z=3; bg=[(46,20,62),(8,8,10),(196,170,150)]; sh=Image.new('RGBA',(len(pics)*(N+6)*Z+6*Z,(len(bg)*(N+8)+30+12)*Z),(46,20,62,255)); d=ImageDraw.Draw(sh)
        for r,c in enumerate(bg): d.rectangle((0,r*(N+8)*Z,sh.width,(r+1)*(N+8)*Z),fill=c+(255,))
        for i,p in enumerate(pics):
            for r in range(len(bg)): sh.alpha_composite(p.resize((N*Z,N*Z),Image.NEAREST),((6+i*(N+6))*Z,(4+r*(N+8))*Z))
            sh.alpha_composite(p.resize((28,28),Image.LANCZOS).resize((28*Z,28*Z),Image.NEAREST),((6+i*(N+6))*Z,(len(bg)*(N+8)+6)*Z))
        sh.save(sys.argv[1])
if __name__=='__main__': page(sys.argv[2]) if sys.argv[1:2]==['page'] else main()
