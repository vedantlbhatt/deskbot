# Copies the robot's own page and pictures (../robot-source-code/deskbot) into this folder. Run it after page.h or gallery.h changes.
import re,io,os
from PIL import Image
os.chdir(os.path.dirname(os.path.abspath(__file__))); D='../robot-source-code/deskbot/'
h=open(D+'page.h').read(); p=h[h.index('R"HTML(')+7:h.index(')HTML"')]
def r(a,b,n=1):
    global p
    assert p.count(a)==n,(p.count(a),a); p=p.replace(a,b)
r("Robot not reachable. Same WiFi?","No internet on this phone?",2)
r("if(S.tz!==undefined&&(","if(S.tz!==undefined&&!S.tzs&&(")      # a phone in another time zone must not change the robot's clock
r("<title>Deskbot</title>",'<title>Deskbot</title><link rel="apple-touch-icon" href="/icon.png"><meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="Deskbot"><meta name="apple-mobile-web-app-status-bar-style" content="black">')
open('page.html','w').write(p)
g=open(D+'gallery.h').read(); d=bytes(map(int,re.findall(r'\d+',g[g.index('= {')+3:]))); open('gallery.webp','wb').write(d)
im=Image.open(io.BytesIO(d)).convert('RGB'); i=47+16                     # the icon is the "Happy" face
x,y=i%10*160,i//10*120; o=Image.new('RGB',(180,180)); o.paste(im.crop((x+20,y,x+140,y+120)).resize((180,180),Image.LANCZOS)); o.save('icon.png')
