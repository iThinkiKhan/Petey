"""LAN-only test source for Petey; displays CAMERA TEST, never robot imagery.
Run only while commissioning, then stop it and restore Petey's actual C6 address.
"""
import argparse,io,json,threading,time
from http.server import ThreadingHTTPServer,BaseHTTPRequestHandler
from PIL import Image,ImageDraw
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--host',required=True);parser.add_argument('--seconds',type=int,default=120)
a=parser.parse_args();stop=threading.Event();started=time.monotonic();counts={'crowd':0,'streams':0,'frames':0}
class Handler(BaseHTTPRequestHandler):
 protocol_version='HTTP/1.1'
 def log_message(self,*args):pass
 def do_GET(self):
  if self.path=='/api/crowd':
   counts['crowd']+=1
   body=json.dumps(dict(schema=1,fresh=True,mode='ready',state='TEST',battery='UNKNOWN',cameraIp=a.host,nearestMm=None,present=None,volts=None)).encode()
   self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.send_header('Connection','close');self.end_headers();self.wfile.write(body);self.close_connection=True;return
  if self.path!='/stream':self.send_error(404);return
  counts['streams']+=1;self.send_response(200);self.send_header('Content-Type','multipart/x-mixed-replace;boundary=gladiator-frame');self.send_header('Transfer-Encoding','chunked');self.send_header('Cache-Control','no-store');self.end_headers()
  def chunk(b):self.wfile.write(('%x\r\n'%len(b)).encode()+b+b'\r\n');self.wfile.flush()
  try:
   while not stop.is_set():
    seq=counts['frames'];im=Image.new('RGB',(320,240));d=ImageDraw.Draw(im)
    for i,c in enumerate(['red','lime','blue','white']):d.rectangle((i*80,0,i*80+79,239),fill=c)
    d.rectangle((8,8,311,55),fill='black');d.text((16,16),'CAMERA TEST / NO ROBOT IMAGE',fill='white');d.text((16,35),f'Frame {seq} / {time.monotonic()-started:.2f} s',fill='white')
    d.rectangle((seq%280,95,seq%280+39,155),fill='black')
    b=io.BytesIO();im.save(b,format='JPEG',quality=80,subsampling=2);jpeg=b.getvalue()
    chunk(b'\r\n--gladiator-frame\r\n');chunk(('Content-Type: image/jpeg\r\nContent-Length: %d\r\n\r\n'%len(jpeg)).encode());chunk(jpeg);counts['frames']+=1;stop.wait(1/15)
  except (BrokenPipeError,ConnectionResetError,ConnectionAbortedError,TimeoutError):pass
servers=[ThreadingHTTPServer((a.host,p),Handler) for p in (80,81)]
for s in servers:s.daemon_threads=True;threading.Thread(target=s.serve_forever,daemon=True).start()
print('Camera test source ready on '+a.host+' (ports 80/81)',flush=True)
try:stop.wait(a.seconds)
finally:
 stop.set()
 for s in servers:s.shutdown();s.server_close()
 print(json.dumps(counts),flush=True)
