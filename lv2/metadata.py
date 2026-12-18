"""Generate the Fast LV2 bundle using Dwarf's original port order."""
import json,shutil
from pathlib import Path
ports=[
("ModSource","Mod source",0.,1.,.5,.640625,""),
("ModDepth","Mod depth",0.,1.,0.,.78125,""),
("Mix","Mix",0.,1.,.5,.415459,""),
("EnvTime","Envelope",.1,3.,1.,1.493961,"s"),
("FreqLow","Low freq",50.,1000.,200.,290.942017,"hz"),
("FreqHigh","High freq",1500.,23520.,6000.,4043.604980,"hz"),
("Mode","Mode",-3.,3.,0.,-.174107,""),
("PitchMix","Pitch mix",0.,1.,.5,.596618,""),
("PitchShift","Pitch shift",-6.,6.,0.,0.,"semitone12TET"),
("LFOSpeed","LFO speed",.1,10.,.1,4.978261,"hz"),
("DecayLow","Low decay",1.,8.,3.,1.2,"s"),
("DecayHigh","High decay",1.,8.,2.,2.200483,"s")]
order=[8,6,7,2,0,1,9,3,4,5,10,11]
prefix='''@prefix lv2: <http://lv2plug.in/ns/lv2core#> .
@prefix rdfs: <http://www.w3.org/2000/01/rdf-schema#> .
@prefix pset: <http://lv2plug.in/ns/ext/presets#> .
@prefix doap: <http://usefulinc.com/ns/doap#> .
@prefix foaf: <http://xmlns.com/foaf/0.1/> .
@prefix mod: <http://moddevices.com/ns/mod#> .
@prefix units: <http://lv2plug.in/ns/extensions/units#> .
@prefix modgui: <http://moddevices.com/ns/modgui#> .
'''
variant='Fast'
key=variant.lower()
name='Shimmizita '+variant
uri='urn:plugarikehitys:shimmizita-'+key
preset=uri+':bass-ambience'
bundle=Path('build/lv2')/('Shimmizita'+variant+'.lv2')
gui=bundle/'modgui'
gui.mkdir(parents=True,exist_ok=True)
shutil.copyfile('build/'+key+'.so',bundle/'shimmizita.so')
shutil.copyfile('COPYING',bundle/'COPYING')
(bundle/'manifest.ttl').write_text(prefix+f'''
<{uri}> a lv2:Plugin ;
lv2:binary <shimmizita.so> ;
rdfs:seeAlso <shimmizita.ttl>, <modgui.ttl> .
<{preset}> a pset:Preset ;
lv2:appliesTo <{uri}> ;
rdfs:label "Bass ambience" ;
rdfs:seeAlso <bass.ttl> .
<{uri}#default> a pset:Preset ; lv2:appliesTo <{uri}> ;
rdfs:label "Default" ; rdfs:seeAlso <default.ttl> .
''')
entries=[]
for i,(sym,label,kind) in enumerate([('out','Out L','Output'),('in','In L','Input'),('out1','Out R','Output'),('in1','In R','Input')]):
    entries.append(f'[ a lv2:AudioPort, lv2:{kind}Port ; lv2:index {i} ; lv2:symbol "{sym}" ; lv2:name "{label}" ]')
presets=[]
defaults=[]
for i,(sym,label,lo,hi,value,board,unit) in enumerate(ports,4):
    extra=' ; units:unit units:'+unit if unit else ''
    entries.append(f'[ a lv2:ControlPort, lv2:InputPort ; lv2:index {i} ; lv2:symbol "{sym}" ; lv2:name "{label}" ;\n        lv2:minimum {lo} ; lv2:maximum {hi} ; lv2:default {value}{extra} ]')
    defaults.append(f'[ lv2:symbol "{sym}" ; pset:value {value} ]')
    presets.append(f'[ lv2:symbol "{sym}" ; pset:value {board} ]')
(bundle/'shimmizita.ttl').write_text(prefix+f'''
<{uri}> a lv2:Plugin, lv2:ReverbPlugin, doap:Project ;
doap:name "{name}" ;
doap:homepage <https://github.com/awkinnunen/Shimmizita-Fast> ;
mod:brand "awkinnunen" ; mod:label "{name}" ;
doap:developer [ foaf:name "Guitarix team" ] ;
doap:maintainer [ foaf:name "awkinnunen" ] ;
doap:license <https://www.gnu.org/licenses/old-licenses/gpl-2.0.html> ;
lv2:minorVersion 2 ; lv2:microVersion 0 ;
lv2:optionalFeature lv2:hardRTCapable ;
rdfs:comment "Stereo shimmer reverb derived from Guitarix Gxshimmizita. Eight feedback lines with independent modulated pitch shifting. Mod source blends envelope (0) and LFO (1). Pitch mix also affects the delay at zero shift. Start with Bass ambience for a short reverb without pitch transposition." ;
lv2:port '''+',\n    '.join(entries)+' .\n')
(bundle/'default.ttl').write_text(prefix+f'<{uri}#default> a pset:Preset ; lv2:appliesTo <{uri}> ; lv2:port '+',\n    '.join(defaults)+' .\n')
(bundle/'bass.ttl').write_text(prefix+f'''
<{preset}> a pset:Preset ; lv2:appliesTo <{uri}> ;
rdfs:label "Bass ambience" ;
lv2:port '''+',\n    '.join(presets)+' .\n')
(bundle/'modgui.ttl').write_text(prefix+f'''
<{uri}> modgui:gui [
modgui:resourcesDirectory <modgui> ;
modgui:iconTemplate <modgui/icon.html> ;
modgui:stylesheet <modgui/style.css> ;
modgui:screenshot <modgui/screenshot.png> ;
modgui:thumbnail <modgui/thumbnail.png> ;
modgui:brand "awkinnunen" ; modgui:label "{name}"
] .
''')
cells=[]
for j in order:
    sym,label,lo,hi,value,_,unit=ports[j]
    display=f'{value:.2f}'+{'hz':' Hz','s':' s','semitone12TET':' st','':''}[unit]
    cells.append(f'''<div class="sf-control"><span>{label}</span>
  <div class="sf-ring"><div class="sf-dial" mod-role="input-control-port" mod-port-symbol="{sym}" title="{label}" mod-widget-rotation="270"></div></div>
  <b mod-role="input-control-value" mod-port-symbol="{sym}">{display}</b></div>''')
html=Path('lv2/icon.html').read_text().replace('CONTROL_GRID','\n'.join(cells))
(gui/'icon.html').write_text(html.replace('VARIANT',variant))
(gui/'style.css').write_text(Path('lv2/style.css').read_text().replace('ACCENT','#78edda'))
for filename in ['screenshot.png','thumbnail.png']:
    shutil.copyfile(Path('lv2')/key/filename,gui/filename)
Path('build/ports.json').write_text(json.dumps(ports))
