"""How far each place lies from the edge of its street, out of the fine map -> data/game/streets.bin. ui/streets.py <radar 4096>"""
import sys,cv2,numpy as np
S=cv2.imread(sys.argv[1],-1); B=((S[:,:,:3].max(2)<60)&(S[:,:,3]>200)).astype('u1')
D=cv2.distanceTransform(cv2.copyMakeBorder(B,1,1,1,1,cv2.BORDER_CONSTANT),cv2.DIST_L2,5)[1:-1,1:-1]*(4000/4096)
d=np.minimum((cv2.resize(D,(2048,2048),interpolation=cv2.INTER_AREA)+.5).astype(int),15).astype('u1')
(d[:,::2]|d[:,1::2]<<4).astype('u1').tofile('data/game/streets.bin')
