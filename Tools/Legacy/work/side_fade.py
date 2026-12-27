from PIL import Image
import numpy as np
alpha=np.zeros((12,256,4),dtype=np.uint8)
alpha[:,:,3] = np.uint8(np.linspace(1,0,256)[None,:]**1.15*255)
Image.fromarray(alpha).save('outputs/JumpRift/Content/Duel/Art/side_fade.png')
