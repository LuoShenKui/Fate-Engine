#!/usr/bin/env python3
"""Measure the actual native street fixture without per-frame readback.
Control and profiled run share gameplay input; the frame-cost trace is opt-in.
Software Vulkan measurements are not a physical-device performance certification.
"""
from __future__ import annotations
import argparse,hashlib,json,math,os
from pathlib import Path
import subprocess

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def files(root):return {p.relative_to(root).as_posix():digest(p) for p in root.rglob('*') if p.is_file()}

def publication_count(flags,hz):
    if type(hz) is not int or hz not in (0,8,12,24,30):
        raise ValueError('Unsupported authored pose rate')
    if not hz:
        if not all(flags):raise ValueError('Continuous pose publication missing')
    else:
        # Fixed-step clock has an initially published pose, so account for
        # start/end rounding by one exposure, not an arbitrary fixed 12Hz gate.
        expected=len(flags)*hz/60
        if not math.floor(expected)-1<=sum(flags)<=math.ceil(expected)+1:
            raise ValueError('Fixed pose publication count disagrees with authored rate')
    return sum(flags)

def indexed_publications(lines,key,frames):
    rows=[l.split(',') for l in lines if l.startswith(key+',')]
    if len(rows)!=frames or any(len(r)!=(6 if key=='StreetAdaptivePose' else 4) or int(r[1])!=i
                               for i,r in enumerate(rows)):
        raise ValueError('Incomplete or misindexed '+key)
    return rows

def verify_publications(document,lines,metrics):
    char=document.get('character',{});flags=[r['pose_publication'] for r in metrics];frames=len(flags)
    profile=char.get('presentation_pose_hz_by_state')
    if profile is not None:
        rows=indexed_publications(lines,'StreetAdaptivePose',frames)
        names=('idle','move','air','sprint')
        if set(profile)!=set(names):raise ValueError('Invalid authored adaptive pose profile')
        for r,flag in zip(rows,flags):
            state=int(r[3]);hz=int(r[2]);pub=int(r[4]);held=int(r[5])
            if state not in range(4) or hz!=profile[names[state]] or pub not in (0,1) or held not in (0,1) or bool(pub)!=flag:
                raise ValueError('Actual adaptive pose publication disagrees with the authored state/trace')
        primary=sum(flags)
    else:
        primary=publication_count(flags,char.get('presentation_pose_hz',0))
    additional=[]
    for actor in document.get('additional_actors',[]):
        binding=actor['character']
        if 'route_goal_meters' not in binding:continue
        rows=indexed_publications(lines,'AdditionalActorExposure',frames)
        hz=binding.get('presentation_pose_hz',0)
        if any(int(r[3])!=hz or int(r[2]) not in (0,1) for r in rows):
            raise ValueError('Routed actor publication rate disagrees with signed descriptor')
        additional.append({'id':actor['id'],'authored_hz':hz,'publications':publication_count([bool(int(r[2])) for r in rows],hz)})
    return primary,additional

def verify_timing_summary(metrics,summary):
    # Independently reproduce the runtime's warm-up exclusion, nearest-rank
    # percentiles and delayed GPU sample selection from the individual rows.
    warm=metrics[30:]
    values={name:[r[field] for r in warm if r[field] is not None]
            for name,field in (('frame_wall','frame_wall_ms'),('physics','physics_ms'),
                ('actor_prepare','actor_prepare_ms'),('render_submit','render_submit_ms'),
                ('frame_wait','frame_wait_ms'),('render_thread','render_thread_ms'))}
    last=None;gpu=[]
    for row in warm:
        if row['gpu_ms'] is None:continue
        frame=row['gpu_frame']
        if last is not None and frame<last:raise ValueError('Delayed GPU frame moved backwards')
        if frame!=last:gpu.append(row['gpu_ms']);last=frame
    values['gpu_delayed_unique']=gpu
    for key,observed in values.items():
        reported=summary[key];ordered=sorted(observed)
        if reported['samples']!=len(ordered):raise ValueError('Incorrect warmup/sample count for '+key)
        for quantile,label in ((.5,'median_ms'),(.95,'p95_ms')):
            actual=ordered[math.ceil(quantile*len(ordered))-1] if ordered else None
            claim=reported[label]
            if actual is None:
                if claim is not None:raise ValueError('Unexpected empty metric '+key)
            elif claim is None or not math.isclose(actual,claim,rel_tol=2e-6,abs_tol=1e-6):
                raise ValueError('Timing summary disagrees with individual samples: '+key)
    return True

def prepare_by_publication(metrics,lines,additional):
    # Classification is by exposure states, not a claim of exclusive
    # per-actor CPU time. It reveals where combined prepare spikes occur.
    npc=indexed_publications(lines,'AdditionalActorExposure',len(metrics)) if additional else None
    groups={}
    for i,row in enumerate(metrics[30:],30):
        primary='published' if row['pose_publication'] else 'held'
        peer=('published' if int(npc[i][2]) else 'held') if npc else 'absent'
        groups.setdefault('primary_'+primary+'__npc_'+peer,[]).append(row['actor_prepare_ms'])
    return {key:{'samples':len(v),'median_ms':sorted(v)[math.ceil(.5*len(v))-1],
                          'p95_ms':sorted(v)[math.ceil(.95*len(v))-1]}
            for key,v in sorted(groups.items())}

def main(runtime,project,output):
    runtime=runtime.resolve(strict=True);project=project.resolve(strict=True);output=output.resolve()
    if output==project.parent or output.is_relative_to(project.parent):raise ValueError('Evidence must be outside Project')
    output.mkdir()
    before=files(project.parent);runtime_hash=digest(runtime)
    env={k:v for k,v in os.environ.items() if not k.startswith('FATE_NATIVE_SMOKE_') and k!='FATE_NATIVE_FRAME_COST_TRACE'}
    env.update(FATE_NATIVE_SMOKE_SOLE_TRACE='1',FATE_NATIVE_SMOKE_GAIT_PHASE='1',
               FATE_NATIVE_SMOKE_SOLE_MATERIAL='F00_001_01_Shoes_01_CLOTH',
               FATE_NATIVE_SMOKE_STREET_CAMERA='orbit-wide')
    def run(name,traced):
        settings=dict(env)
        if traced:settings['FATE_NATIVE_FRAME_COST_TRACE']='1'
        path=output/(name+'.log')
        with path.open('w') as f:
            subprocess.run([runtime,'--smoke-project-headless',project],cwd=output,env=settings,stdout=f,stderr=subprocess.STDOUT,check=True,timeout=600)
        log=path.read_text().splitlines()
        if not log or log[-1]!='Fate Native Room GPU bootstrap exited cleanly.':raise ValueError('Incomplete runtime: '+name)
        return log
    baseline=run('control',False);profile=run('profile',True)
    if any(l.startswith('NativeFrameCost,') for l in baseline):raise ValueError('Inactive trace recorded frames')
    traces={}
    for key in ('StreetCamera','Sole','Gait','StreetFaceMotion','StreetExpression',
                'StreetAdaptivePose','StreetJoltCloth','StreetGarmentContact','Support','SupportSolve',
                'AdditionalNativeJoltGarment','AdditionalActorRoute','AdditionalActorExposure',
                'AdditionalActorCloth','AdditionalActorGarmentContact'):
        a=[l for l in baseline if l.startswith(key+',')];b=[l for l in profile if l.startswith(key+',')]
        if a!=b:raise ValueError('Profiling changed '+key)
        traces[key]=len(a)
    if traces['StreetCamera']!=168 or traces['Sole']!=168:raise ValueError('Street route incomplete')
    raw=[l.split(',')[1:] for l in profile if l.startswith('NativeFrameCost,')]
    if len(raw)!=168:raise ValueError('Expected 168 actual frame timings')
    metrics=[]
    for i,row in enumerate(raw):
        if len(row)!=13 or int(row[0])!=i or int(row[12]) not in (0,1):raise ValueError('Malformed frame profile row')
        ms=[float(x) for x in row[1:8]]
        if not all(math.isfinite(x) and x>=0 for x in ms[:5]):raise ValueError('Negative/ill-formed CPU frame cost')
        if any(not math.isfinite(x) or (x<0 and x!=-1) for x in ms[5:]):raise ValueError('Ill-formed optional timing')
        metrics.append({'index':i,'frame_wall_ms':ms[0],'physics_ms':ms[1],'actor_prepare_ms':ms[2],
                        'render_submit_ms':ms[3],'frame_wait_ms':ms[4],'render_thread_ms':None if ms[5]==-1 else ms[5],
                        'gpu_ms':None if ms[6]==-1 else ms[6],'gpu_frame':int(row[8]),'draws':int(row[9]),
                        'computes':int(row[10]),'blits':int(row[11]),'pose_publication':bool(int(row[12]))})
    document=json.loads(project.read_text())
    pubs,additional_publications=verify_publications(document,profile,metrics)
    summary={}
    for line in profile:
        if not line.startswith('NativeFrameCostSummary,'):continue
        _,name,count,median,p95=line.split(',')
        summary[name]={'samples':int(count),'median_ms':None if float(median)<0 else float(median),
                       'p95_ms':None if float(p95)<0 else float(p95)}
    verify_timing_summary(metrics,summary)
    context=[l for l in profile if l.startswith('NativeFrameCostContext,')]
    if len(context)!=1 or ',headless,1280,720,gpu_frame_delayed,' not in context[0]:raise ValueError('Wrong actual profile target')
    if files(project.parent)!=before or digest(runtime)!=runtime_hash:raise ValueError('Profiling modified signed source/runtime')
    result={'runtime_sha256':runtime_hash,'context':context[0],'frames':168,'pose_publications':pubs,'additional_pose_publications':additional_publications,'warmup_frames':30,
            'motion_control_exact':traces,'samples':summary,'prepare_by_publication':prepare_by_publication(metrics,profile,additional_publications),
            'actual_measurements':metrics,'physical_gpu_certified':False,
            'scope':'Headless native game viewport. GPU timings refer to delayed frames. Software drivers do not establish device shipping FPS.'}
    (output/'receipt.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='actual_measurements'},indent=2))
if __name__=='__main__':
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('runtime',type=Path);a.add_argument('project',type=Path);a.add_argument('output',type=Path);v=a.parse_args();main(v.runtime,v.project,v.output)
