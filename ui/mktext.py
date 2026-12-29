"""The game's five texts with the Xbox controller in them. ui/mktext.py <RUNDATA> <out>"""
import sys,os; sys.path.insert(0,'ui'); from gxt import *
W={'ENGLISH':dict(ls='left stick',rs='right stick',u='up',d='down',l='left',r='right',a='and',o='or',dp='D-pad',hold='',click='right stick (click)',lc='left stick (click)'),
'SPANISH':dict(ls='stick izquierdo',rs='stick derecho',u='arriba',d='abajo',l='izquierda',r='derecha',a='y',o='o',dp='cruceta',click='stick derecho (pulsar)',lc='stick izquierdo (pulsar)'),
'FRENCH':dict(ls='stick gauche',rs='stick droit',u='haut',d='bas',l='gauche',r='droite',a='et',o='ou',dp='croix',click='stick droit (enfoncer)',lc='stick gauche (enfoncer)'),
'GERMAN':dict(ls='linker Stick',rs='rechter Stick',u='oben',d='unten',l='links',r='rechts',a='und',o='oder',dp='Steuerkreuz',click='rechter Stick (drücken)',lc='linker Stick (drücken)'),
'ITALIAN':dict(ls='levetta sinistra',rs='levetta destra',u='su',d='giù',l='sinistra',r='destra',a='e',o='o',dp='croce',click='levetta destra (premere)',lc='levetta sinistra (premere)')}
import mkbuttons
KEY={k:'~%s~'%c for c,k in mkbuttons.GAME}      # the buttons among the game's letters, each a letter between tildes (rt/letters.cpp)
def keys(w,pics=True):      # pics: the buttons as pictures; without, as the words they were before
    if pics: k=KEY; dp=lambda d:k[{'u':'DUP','d':'DDOWN','l':'DLEFT','r':'DRIGHT','lr':'DLR'}[d]]; ls,rs,click,lc=k['LS'],k['RS'],k['R3'],k['L3']; lr,ud,sl,sr,ru,rd=k['LSLR'],k['LSUD'],k['LSL'],k['LSR'],k['RSU'],k['RSD']
    else:
        k={n:n for n in KEY}; dp=lambda d:'%s %s'%(w['dp'],'%s/%s'%(w['l'],w['r']) if d=='lr' else w[d]); ls,rs,click,lc=w['ls'],w['rs'],w['click'],w['lc']
        lr='%s %s/%s'%(ls,w['l'],w['r']); ud='%s %s/%s'%(ls,w['u'],w['d']); sl='%s %s'%(ls,w['l']); sr='%s %s'%(ls,w['r']); ru='%s %s'%(rs,w['u']); rd='%s %s'%(rs,w['d'])
    LB,RB,LT,RT=(k[n] for n in ('LB','RB','LT','RT')); A,B,X,Y='~X~','~O~','~S~','~T~'
    return dict(AMBUY=A,AMEXI=B,AMLEF=dp('l'),AMRIG=dp('r'),ANS=LB,CVEIW=dp('u'),DOARM='%s %s %s'%(LB,w['a'],RB),DOSIN=A,DOSLR=lr,DOSUD=ud,FIREH=ls,FLDN=dp('r'),FLUP=dp('l'),FREE1=dp('d'),FREE2=ls,GOLFU=A,HEPI=lr,HERO=rs,
      PDBAK=click,PDCTL=rs,PDCWE=dp('lr'),PDFW=RT,PDLO1=rs,PDLO2=rs,PDLT=LT,PDSPR=A,PUBL=X,PUCF=LB,PUGR=Y,PUHA=A,PUNA=B,PUTE=LT,SNSLO=LB,
      SNZI=dp('u'),SNZO=dp('d'),SWIMD=ls,SWIMF=A,SWIMO=X,TAXJU=lc,TGSUB=dp('d'),VEACC=RT,VEBRK=LT,VECRS=dp('lr'),
      VEEE=Y,VEHB=A,VEHN=lc,VELB=click,VELL='%s + %s'%(RB,sl),VELR='%s + %s'%(RB,sr),VEMAG=B,VESTR=lr,VETD=rd,VETU=ru,VEWE2='%s + %s'%(LT,RT),VEWEI=ud,VEWEL=rs,VEWEP=B,VEWEU=ud)
EN={'H_OF_03':'Use the~h~ ~k~ ~PDLO1~ ~w~to look around while on foot.','FEC_HBB':'Hand brake~h~ ~k~ ~VEHB~','H_IV_13':"Press~h~ ~k~ ~VEBRK~ ~w~to use the vehicle's ~h~brakes~w~, or reverse if the vehicle has stopped.",
 'AUTOLD':'Loading, do not switch off the console.','CDERROR':"Error reading the game's files",'MEMCHKA':'The storage is not found. At least','MEMCHKC':'There is insufficient space on the storage. At least',
 'SS_DEC':'Do you want to save this screenshot? Press ~X~ to save or press ~O~ to go back to the game.','SS_WAI':'Please wait... Saving...','SS_SUC':'Saving successful! Press ~X~ to go back to the game.'}
TB='FEB_MAP FEH_BRI FEH_LOA FEB_STA FEB_CON FEB_AUD FEB_DIS FEH_MP'.split()
TABS={k:dict(zip(TB,v.split(','))) for k,v in dict(SPANISH='Mapa,Info,Juego,Datos,Mandos,Audio,Vídeo,Multi',FRENCH='Carte,Infos,Partie,Stats,Touches,Sons,Écran,Multi',GERMAN='Karte,Info,Spiel,Stats,Tasten,Audio,Video,Multi',ITALIAN='Mappa,Info,Gioco,Dati,Tasti,Audio,Video,Multi',
 PORTUGU='Mapa,Info,Jogo,Dados,Controle,Áudio,Vídeo,Multi',RUSSIAN='Карта,Инфо,Игра,Счёт,Кнопки,Звук,Экран,Мульти',FILIPIN='Mapa,Info,Laro,Datos,Kontrol,Audio,Video,Multi',POLISH='Mapa,Info,Gra,Staty,Pad,Dźwięk,Obraz,Multi',JAPANES='地図,情報,ゲーム,記録,操作,音声,画面,マルチ').items()}      # the tabs of the pause menu are narrow
def main():
  src,out=sys.argv[1:3]; os.makedirs(out,exist_ok=True)
  for L,w in W.items():
      R=load('%s/%s.GXT'%(src,L)); K=keys(w); used=set()
      for nm,pre,l in R:
          for e in l:
              k=e[0].rstrip(b'\0').decode('latin1')
              if k[:1]=='C' and k[1:2] in '0123' and k[2:] in K: e[1]=K[k[2:]]; used.add(k[2:])
              elif k=='FEP_STA' and L in TABS: e[1]=TABS[L]['FEB_STA']
              elif k in TABS.get(L,{}): e[1]=TABS[L][k]
              elif L=='ENGLISH' and k in EN: e[1]=EN[k]
      print(L,len(used),set(K)-used); save('%s/%s.GXT'%(out,L),R)

if __name__=='__main__': main()
