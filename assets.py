from PIL import Image,ImageDraw
import math,struct,wave
# Draw the Chirp songbird at high resolution for clean edges at tray sizes.
im=Image.new('RGBA',(1024,1024))
d=ImageDraw.Draw(im)
navy='#09282e'
d.rounded_rectangle((14,14,1010,1010),246,'#83e9ca')
d.polygon([(157,429),(390,521),(351,698)],fill=navy)
d.ellipse((237,382,772,834),fill=navy)
d.ellipse((408,218,818,632),fill=navy)
d.polygon([(783,365),(925,443),(759,488)],fill=navy)
d.ellipse((635,330,714,409),fill='#fff7da')
d.ellipse((649,336,700,387),fill=navy)
d.polygon([(164,344),(487,450),(592,551),(447,674)],fill='#ffbf56')
d.ellipse((318,424,603,688),fill='#ffbf56')
d.line((786,235,847,164),fill=navy,width=29)
d.line((831,295,926,257),fill=navy,width=29)
im=im.resize((256,256),Image.Resampling.LANCZOS)
im.save('Application/chirp.png')
im.save('Application/board.ico',sizes=[(i,i) for i in [16,20,24,32,36,40,48,64,128,256]])
for name,notes in dict(orbit=[440,660,880,660,440],drop=[784,523,392],pop=[660,990],bell=[1046,1318],laser=[1200,900,600,300],arcade=[523,659,784,1046]).items():
 with wave.open('Application/'+name+'.wav','wb') as f:
  f.setparams((1,2,22050,0,'NONE',''))
  n=4800 if name=='bell' else 2100
  f.writeframes(b''.join(struct.pack('<h',int(18000*math.sin(math.pi*i/n)**2*math.sin(2*math.pi*hz*i/22050))) for hz in notes for i in range(n)))
