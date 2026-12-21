"""Exercise existing LAN services with fixed synthetic input; never log secrets."""
from pathlib import Path
import argparse
from datetime import date
import json
import re
import ssl
import time
import urllib.error
import urllib.parse
import urllib.request
from private_config import load_config

ROOT=Path(__file__).resolve().parents[1]
LIMIT_WAV=769024

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs): return None

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--date',default=date.today().isoformat())
    parser.add_argument('--cleanup-only',action='store_true')
    args=parser.parse_args()
    config=load_config(ROOT)
    context=ssl.create_default_context()
    if config['PETEY_ROOT_CA']: context.load_verify_locations(cadata=config['PETEY_ROOT_CA'])
    opener=urllib.request.build_opener(NoRedirect,urllib.request.HTTPSHandler(context=context))
    fixtures=ROOT/'evidence/live-services'
    fixtures.mkdir(parents=True,exist_ok=True)
    record_path=ROOT/'evidence/services-validation.json'
    previous=json.loads(record_path.read_text(encoding='utf-8')) if record_path.exists() else {}
    result={'date':args.date,'source':'PC to existing LAN services; synthetic input only','physical_microphone_test':False,'stages':{}}
    if 'inference_followup' in previous:
        result['inference_followup']=previous['inference_followup']

    def exchange(method,url,body=None,kind=None,request_id=None,deferred=False,limit=2048,timeout=12):
        headers={'Authorization':'Bearer '+config['PETEY_BRIDGE_TOKEN'],'Connection':'close'}
        if kind: headers['Content-Type']=kind
        if request_id: headers['X-Petey-Request-ID']=str(request_id)
        if deferred: headers['Prefer']='respond-async'
        request=urllib.request.Request(url,data=body,headers=headers,method=method)
        with opener.open(request,timeout=timeout) as response:
            if response.status==204: return response.status,response.headers.get_content_type(),b''
            length=response.headers.get('Content-Length','')
            if response.headers.get('Transfer-Encoding') or not length.isascii() or not length.isdigit() or int(length)>limit:
                raise ValueError('Unbounded response')
            data=response.read(limit+1)
            if len(data)!=int(length): raise ValueError('Response length mismatch')
            return response.status,response.headers.get_content_type(),data

    def stage(name,fn):
        start=time.monotonic()
        try:
            details=fn();result['stages'][name]={'passed':True,'seconds':round(time.monotonic()-start,3),**details}
        except Exception as error:
            result['stages'][name]={'passed':False,'seconds':round(time.monotonic()-start,3),'error_type':type(error).__name__}
            if isinstance(error,urllib.error.HTTPError): result['stages'][name]['http_status']=error.code
        print(name+': '+('PASS' if result['stages'][name]['passed'] else 'FAIL'),flush=True)

    local_ai=config['PETEY_LOCAL_AI_URL']
    origin=urllib.parse.urlsplit(local_ai)
    if args.cleanup_only:
        pending=json.loads((fixtures/'pending.json').read_bytes())
        assert re.fullmatch('[0-9a-f]{32}',pending['job_id'])
        url=urllib.parse.urlunsplit((origin.scheme,origin.netloc,origin.path.rstrip('/')+'/jobs/'+pending['job_id'],'',''))
        status,_,_=exchange('DELETE',url,timeout=2)
        assert status==204
        record_path=ROOT/'evidence/services-validation.json'
        record=json.loads(record_path.read_text())
        record['job_cleanup_status']=status
        record['cleanup_validation']='Authenticated idempotent DELETE rechecked after handling bodyless HTTP 204'
        record_path.write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8')
        print('Deferred job cleanup: PASS (204)');return 0
    health=urllib.parse.urlunsplit((origin.scheme,origin.netloc,'/health','',''))
    def health_check():
        code,kind,body=exchange('GET',health)
        data=json.loads(body)
        assert code==200 and kind=='application/json' and data.get('service')=='local-ai-service' and 'text.reply' in data.get('capabilities',[])
        return {'status':code,'deferred_replies':data.get('deferred_replies') is True}
    stage('local_ai_health',health_check)

    def tts_check():
        code,kind,body=exchange('POST',config['PETEY_TTS_URL'],b'Set tea timer for five minutes.','text/plain',limit=LIMIT_WAV)
        assert code==200 and kind=='audio/wav'
        (fixtures/'speech.wav').write_bytes(body)
        return {'status':code,'wav_bytes':len(body)}
    stage('piper_speech',tts_check)

    def asr_check():
        assert result['stages']['piper_speech']['passed']
        code,kind,body=exchange('POST',config['PETEY_TRANSCRIBE_URL'],(fixtures/'speech.wav').read_bytes(),'audio/wav',request_id=4201,timeout=20)
        data=json.loads(body)
        assert code==200 and kind=='application/json' and data.get('request_id')==4201 and data.get('kind')=='transcript'
        (fixtures/'transcript.json').write_bytes(body)
        return {'status':code,'transcript_bytes':len(data['text'])}
    stage('transcription_of_synthetic_speech',asr_check)

    def local_ai_check():
        payload=json.dumps({'version':1,'request_id':4202,'text':'What is two plus two? Answer with one short sentence.','capabilities':'text.reply'}).encode()
        code,kind,body=exchange('POST',local_ai,payload,'application/json',deferred=True)
        polls=0;job_url=None;deadline=time.monotonic()+110
        try:
            while code==202:
                data=json.loads(body)
                assert kind=='application/json' and data.get('request_id')==4202 and data.get('privacy')=='private'
                assert re.fullmatch('[0-9a-f]{32}',data['job_id']) and 500<=data['retry_after_ms']<=5000
                next_url=urllib.parse.urlunsplit((origin.scheme,origin.netloc,origin.path.rstrip('/')+'/jobs/'+data['job_id'],'',''))
                assert job_url is None or job_url==next_url
                job_url=next_url
                (fixtures/'pending.json').write_bytes(body)
                if time.monotonic()>=deadline: raise TimeoutError('Local AI deadline')
                time.sleep(data['retry_after_ms']/1000)
                code,kind,body=exchange('GET',job_url,timeout=4)
                polls+=1
            data=json.loads(body)
            assert code==200 and kind=='application/json' and data.get('kind')=='answer' and data.get('request_id')==4202 and data.get('privacy')=='private'
            (fixtures/'answer.json').write_bytes(body)
            return {'status':code,'polls':polls,'reply_bytes':len(data['text'])}
        finally:
            if job_url:
                try:
                    retired,_,_=exchange('DELETE',job_url,timeout=2)
                    result['job_cleanup_status']=retired
                except Exception:
                    result['job_cleanup_status']='unavailable'
    stage('local_ai_deferred_reply',local_ai_check)
    (ROOT/'evidence/services-validation.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    return 0 if all(stage['passed'] for stage in result['stages'].values()) else 1

if __name__=='__main__': raise SystemExit(main())
