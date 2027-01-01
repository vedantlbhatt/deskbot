# Copies the face pictures out of the robot's software (../robot-source-code/deskbot/gallery.h) for the website. Run it after gallery.h changes. The page itself is made in web/.
import re,io,os
from PIL import Image
os.chdir(os.path.dirname(os.path.abspath(__file__))); D='../robot-source-code/deskbot/'
g=open(D+'gallery.h').read(); d=bytes(map(int,re.findall(r'\d+',g[g.index('= {')+3:]))); open('gallery.webp','wb').write(d)
im=Image.open(io.BytesIO(d)).convert('RGB'); i=47+16                     # the icon is the "Happy" face
x,y=i%10*160,i//10*120; o=Image.new('RGB',(180,180)); o.paste(im.crop((x+20,y,x+140,y+120)).resize((180,180),Image.LANCZOS)); o.save('icon.png')
