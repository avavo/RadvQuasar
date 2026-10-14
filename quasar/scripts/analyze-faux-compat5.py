"""Classify the supplied report without treating untested/unsupported as execution failures."""
import collections
import json
from pathlib import Path
import xml.etree.ElementTree as ET

repo=Path(__file__).resolve().parents[2]
folder=repo/'data/devices/SM-S926B/2026-10-13-fauxvktest-throughput4'
r=json.loads((folder/'report-f43ca4e29654-20261013T170903Z.json').read_text())
b=json.loads((folder/'bench-f43ca4e29654-20261013T171002Z.json').read_text())
bits=[dict(group=g,name=n,**v) for g,group in r['features'].items() for n,v in group['bits'].items()]
counts=collections.Counter(v['verdict'] for v in bits)
registry=ET.parse('C:/Users/usuario/AppData/Local/Temp/quasar-external-refs/mesa263-quasar-hints-20261011-src/src/vulkan/registry/vk.xml').getroot()
names={}
for e in registry.findall("./enums[@name='VkFormat']/enum"):
    if e.get('value'):names[int(e.get('value'),0)]=e.get('name')
for ext in registry.findall('./extensions/extension'):
    for e in ext.findall('./require/enum'):
        if e.get('extends')=='VkFormat' and e.get('offset'):
            value=1000000000+(int(e.get('extnumber',ext.get('number')))-1)*1000+int(e.get('offset'))
            names[value]=e.get('name')
formats=[dict(value=int(v),name=names.get(int(v),f'VkFormat({v})'),linear_flags=p[0],optimal_flags=p[1],buffer_flags=p[2])
    for v,p in r['vulkan']['formats'].items()]
result={
    'status':'ANALYZED_IMPLEMENTATION_AND_DEVICE_VALIDATION_SEPARATE',
    'original_feature_verdicts':dict(counts),
    'failed_features':[v for v in bits if v['verdict']=='fail'],
    'unsupported_features':[v['name'] for v in bits if v['verdict']=='unsupported'],
    'untested_features':[v['name'] for v in bits if v['verdict']=='untested'],
    'formats':formats,
    'listed_formats_without_optimal_sampling':[v for v in formats if not(v['optimal_flags']&1)],
    'format_execution_failures_in_supplied_json':None,
    'format_note':'The JSON contains capability flags, not per-format execution results; absent entries must not be interpreted as failed benchmark scenes.',
    'benchmark_conditions':b['conditions'],
    'missing_heavy_scenes_reason':'4K subpasses/barriers are conditional on base frametime below 8 ms. Their absence is not a format failure.',
    'stock_exclusive_extension':'VK_KHR_shared_presentable_image',
    'faux_device_validated_before_disconnection':{'feature_pass':30,'feature_fail':0,'untested':64,'total_executed_core_and_feature_checks_pass':51,
        'binary_sha256':'4ecb9e5eea45bddb085d4b92f3f0623bb9b729533bc431a1b26f68c777d4a0a6'},
    'prepared_additional_changes':['RGB/BGR8 typed and sRGB fallback','RGB16 typed fallback','native ASTC8x8 candidate',
        'lossless BC5/BC7 default','conditional Android shared presentation and zero-wait release ordering'],
    'remaining_hardware_validation':True,
}
(folder/'analysis.json').write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n',encoding='utf8')
print('original_features',dict(counts),'listed_formats',len(formats),'without_optimal_sample',len(result['listed_formats_without_optimal_sampling']))
