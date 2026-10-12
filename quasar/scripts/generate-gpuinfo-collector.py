import argparse
from pathlib import Path
import re
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser()
parser.add_argument('registry', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
registry = ET.parse(args.registry).getroot()
types = {n.get('name') or n.findtext('name'): n for n in registry.findall('./types/type')}
providers = {}
for ext in registry.findall('./extensions/extension'):
    if 'vulkan' not in ext.get('supported', '').split(',') or ext.get('protect') or ext.get('provisional') == 'true' or ext.get('platform') not in (None, 'android'):
        continue
    for n in ext.findall('./require/type'):
        name = n.get('name')
        while name in types and types[name].get('alias'):
            name = types[name].get('alias')
        providers.setdefault(name, []).append(ext.get('name'))


def members(name):
    return [m for m in types[name].findall('member') if m.get('api') in (None, 'vulkan')
            and m.findtext('name') not in ('sType', 'pNext')]


def supported_members(name):
    return [m for m in members(name) if '*' not in ''.join(m.itertext())]


needed = set()


def need(name):
    while name in types and types[name].get('alias'):
        name = types[name].get('alias')
    if name in needed or name not in types or types[name].get('category') != 'struct':
        return
    needed.add(name)
    for m in supported_members(name):
        need(m.findtext('type'))


core = ['VkPhysicalDeviceProperties', 'VkPhysicalDeviceFeatures', 'VkPhysicalDeviceSubgroupProperties']
core += [f'VkPhysicalDeviceVulkan1{i}{kind}' for i in range(1, 5) for kind in ('Properties', 'Features')]
extensions = []
for name, node in types.items():
    if node.get('category') != 'struct' or node.get('alias') or node.get('protect') or name not in providers:
        continue
    parents = node.get('structextends', '').split(',')
    if 'VkPhysicalDeviceProperties2' not in parents and 'VkPhysicalDeviceFeatures2' not in parents:
        continue
    if name in core or not supported_members(name):
        continue
    stype = next((m.get('values') for m in node.findall('member') if m.findtext('name') == 'sType'), None)
    if not stype:
        continue
    extensions.append((name, stype, 'VkPhysicalDeviceFeatures2' in parents, providers[name]))
for name in core + [r[0] for r in extensions]:
    need(name)

code = r'''
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/system_properties.h>
static FILE *out;
static PFN_vkGetInstanceProcAddr get;
static PFN_vkGetPhysicalDeviceProperties2 props2;
static PFN_vkGetPhysicalDeviceFeatures2 features2;
static VkPhysicalDevice phys;
static VkExtensionProperties *extensions;
static uint32_t extension_count;
static void js(const char *s) {
 fputc('"', out);
 for(const unsigned char *p=(const unsigned char *)s;*p;p++) {
  if(*p=='"' || *p=='\\') {fputc('\\',out);fputc(*p,out);}
  else if(*p<32) fprintf(out,"\\u%04x",*p);
  else fputc(*p,out);
 }
 fputc('"',out);
}
static bool has(const char *name) {
 for(uint32_t i=0;i<extension_count;i++) if(!strcmp(name, extensions[i].extensionName)) return true;
 return false;
}
static void prop(const char *name) {
 char value[PROP_VALUE_MAX]={0}; __system_property_get(name,value); js(value);
}
#define CHECK(x) do {VkResult r=(x);if(r!=VK_SUCCESS) {fprintf(stderr,"query failed: %s = %d\n",#x,r);return 1;}} while(0)
'''
for name in sorted(needed):
    code += f'static void print_{name}(const {name} *v);\n'


def value(kind, expr, string_scalar=False):
    if kind in types and types[kind].get('alias'):
        return value(types[kind].get('alias'), expr, string_scalar)
    if kind in needed:
        return f'print_{kind}(&({expr}));'
    if kind == 'char':
        return f'js({expr});'
    if kind == 'VkBool32' and not string_scalar:
        return f'fputs(({expr}) ? "true" : "false",out);'
    fmt = '%.9g' if kind in ('float', 'double') else '%lld' if kind.startswith('int') else '%llu'
    cast = '(double)' if kind in ('float', 'double') else '(long long)' if fmt == '%lld' else '(unsigned long long)'
    if string_scalar:
        return f'{{char tmp[96];snprintf(tmp,sizeof(tmp),"{fmt}",{cast}({expr}));js(tmp);}}'
    return f'fprintf(out,"{fmt}",{cast}({expr}));'


def member_value(m, base='v->', string_scalar=False):
    name, kind = m.findtext('name'), m.findtext('type')
    declaration = ''.join(m.itertext())
    expr = base + name
    dimensions = re.findall(r'\[([^]]+)\]', declaration)
    if kind == 'char' and dimensions:
        return f'js({expr});'
    if dimensions:
        if len(dimensions) != 1:
            raise ValueError(f'Unsupported array: {declaration}')
        return f'''fputc('[',out);for(unsigned i=0;i<({dimensions[0]});i++) {{if(i)fputc(',',out);{value(kind, expr + '[i]')}}}fputc(']',out);'''
    return value(kind, expr, string_scalar)


for name in sorted(needed):
    code += f'static void print_{name}(const {name} *v) {{ fputc(\'{{\',out);\n'
    for index, m in enumerate(supported_members(name)):
        field = m.findtext('name')
        if index:
            code += "fputc(',',out);"
        code += f'js("{field}");fputc(\':\',out);{member_value(m)}\n'
    code += "fputc('}',out);}\n"

code += r'''
int main(int argc,char **argv) {
 if(argc!=3) {fprintf(stderr,"usage: collector ICD.so report.json\n");return 2;}
 void *library=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
 if(!library) {fprintf(stderr,"%s\n",dlerror());return 1;}
 get=(PFN_vkGetInstanceProcAddr)dlsym(library,"vk_icdGetInstanceProcAddr");
 if(!get) return 1;
 uint32_t api=VK_API_VERSION_1_0;
 PFN_vkEnumerateInstanceVersion enumerate_version=(PFN_vkEnumerateInstanceVersion)get(NULL,"vkEnumerateInstanceVersion");
 if(enumerate_version) CHECK(enumerate_version(&api));
 PFN_vkEnumerateInstanceExtensionProperties enumerate_instance_extensions=(PFN_vkEnumerateInstanceExtensionProperties)get(NULL,"vkEnumerateInstanceExtensionProperties");
 uint32_t instance_extension_count=0;
 CHECK(enumerate_instance_extensions(NULL,&instance_extension_count,NULL));
 VkExtensionProperties *ie=calloc(instance_extension_count,sizeof(*ie));
 CHECK(enumerate_instance_extensions(NULL,&instance_extension_count,ie));
 const char **names=calloc(instance_extension_count,sizeof(*names));
 for(uint32_t i=0;i<instance_extension_count;i++) names[i]=ie[i].extensionName;
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="Quasar headless capabilities collector",.apiVersion=api<VK_API_VERSION_1_4?api:VK_API_VERSION_1_4};
 VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledExtensionCount=instance_extension_count,.ppEnabledExtensionNames=names};
 VkInstance instance;
 PFN_vkCreateInstance create=(PFN_vkCreateInstance)get(NULL,"vkCreateInstance");
 CHECK(create(&ci,NULL,&instance));
 uint32_t count=1;
 PFN_vkEnumeratePhysicalDevices enumerate=(PFN_vkEnumeratePhysicalDevices)get(instance,"vkEnumeratePhysicalDevices");
 CHECK(enumerate(instance,&count,&phys)); if(count!=1) return 1;
 props2=(PFN_vkGetPhysicalDeviceProperties2)get(instance,"vkGetPhysicalDeviceProperties2");
 features2=(PFN_vkGetPhysicalDeviceFeatures2)get(instance,"vkGetPhysicalDeviceFeatures2");
 if(!props2 || !features2) return 1;
 PFN_vkEnumerateDeviceExtensionProperties ed=(PFN_vkEnumerateDeviceExtensionProperties)get(instance,"vkEnumerateDeviceExtensionProperties");
 CHECK(ed(phys,NULL,&extension_count,NULL)); extensions=calloc(extension_count,sizeof(*extensions));
 CHECK(ed(phys,NULL,&extension_count,extensions));
 VkPhysicalDeviceProperties2 p={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2}; props2(phys,&p);
 VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2}; features2(phys,&f);
 out=fopen(argv[2],"wb"); if(!out) return 1;
 fputs("{\"properties\":",out); print_VkPhysicalDeviceProperties(&p.properties);
 fputs(",\"features\":",out); print_VkPhysicalDeviceFeatures(&f.features);
'''
for i in range(1, 5):
    ptype, ftype = f'VkPhysicalDeviceVulkan1{i}Properties', f'VkPhysicalDeviceVulkan1{i}Features'
    code += f'if(p.properties.apiVersion>=VK_API_VERSION_1_{i}) {{\n'
    code += f'{ptype} cp={{.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_{i}_PROPERTIES}};p.pNext=&cp;props2(phys,&p);\n'
    code += f'{ftype} cf={{.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_{i}_FEATURES}};f.pNext=&cf;features2(phys,&f);\n'
    code += f'fputs(",\\\"core1{i}\\\":{{\\\"properties\\\":",out);print_{ptype}(&cp);fputs(",\\\"features\\\":",out);print_{ftype}(&cf);fputc(\'}}\',out);}}\n'
code += r'''
 fputs(",\"extensions\":[",out);
 for(uint32_t i=0;i<extension_count;i++) {if(i)fputc(',',out);fputs("{\"extensionName\":",out);js(extensions[i].extensionName);fprintf(out,",\"specVersion\":%u}",extensions[i].specVersion);}fputc(']',out);
 fputs(",\"instance\":{\"extensions\":[",out);
 for(uint32_t i=0;i<instance_extension_count;i++) {if(i)fputc(',',out);fputs("{\"extensionName\":",out);js(ie[i].extensionName);fprintf(out,",\"specVersion\":%u}",ie[i].specVersion);}fputs("],\"layers\":[]}",out);
 fputs(",\"extended\":{\"deviceproperties2\":[",out);bool first=true;
'''
for name, stype, feature, exts in extensions:
    if feature:
        continue
    condition = ' || '.join(f'has("{ext}")' for ext in exts)
    code += f'if({condition}) {{ {name} v={{.sType={stype}}};p.pNext=&v;props2(phys,&p);\n'
    for m in supported_members(name):
        code += 'if(!first)fputc(\',\',out);first=false;fputs("{\\\"name\\\":",out);'
        code += f'js("{m.findtext("name")}");fputs(",\\\"extension\\\":",out);js("{exts[0]}");fputs(",\\\"value\\\":",out);'
        code += member_value(m, 'v.', True) + "fputc('}',out);\n"
    code += '}\n'
code += 'fputs("],\\\"devicefeatures2\\\":[",out);first=true;\n'
for name, stype, feature, exts in extensions:
    if not feature:
        continue
    condition = ' || '.join(f'has("{ext}")' for ext in exts)
    code += f'if({condition}) {{ {name} v={{.sType={stype}}};f.pNext=&v;features2(phys,&f);\n'
    for m in supported_members(name):
        if m.findtext('type') != 'VkBool32':
            continue
        code += 'if(!first)fputc(\',\',out);first=false;fputs("{\\\"name\\\":",out);'
        code += f'js("{m.findtext("name")}");fputs(",\\\"extension\\\":",out);js("{exts[0]}");fprintf(out,",\\\"supported\\\":%s}}",v.{m.findtext("name")}?"true":"false");\n'
    code += '}\n'
code += 'fputs("]}",out);\n'
formats = {}
for enum in registry.findall('./enums[@name="VkFormat"]/enum'):
    if enum.get('value') and enum.get('name') != 'VK_FORMAT_MAX_ENUM':
        formats[int(enum.get('value'), 0)] = enum.get('name')
for ext in registry.findall('./extensions/extension'):
    if ext.get('protect') or ext.get('provisional') == 'true':
        continue
    for enum in ext.findall('./require/enum[@extends="VkFormat"]'):
        if enum.get('offset'):
            number = 1000000000 + (int(enum.get('extnumber') or ext.get('number')) - 1) * 1000 + int(enum.get('offset'))
            formats[number] = enum.get('name')
code += 'static const VkFormat formats[]={' + ','.join(str(f) for f in sorted(formats)) + '};\n'
code += r'''
 PFN_vkGetPhysicalDeviceFormatProperties2 format_properties=(PFN_vkGetPhysicalDeviceFormatProperties2)get(instance,"vkGetPhysicalDeviceFormatProperties2");
 fputs(",\"formats\":[",out);
 for(unsigned i=0;i<sizeof(formats)/sizeof(formats[0]);i++) {
  VkFormatProperties3 fp3={.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
  VkFormatProperties2 fp={.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2,.pNext=&fp3};
  format_properties(phys,formats[i],&fp);
  if(i)fputc(',',out);
  fprintf(out,"[%u,{\"linearTilingFeatures\":\"%llu\",\"optimalTilingFeatures\":\"%llu\",\"bufferFeatures\":\"%llu\",\"supported\":%s}]",formats[i],(unsigned long long)fp3.linearTilingFeatures,(unsigned long long)fp3.optimalTilingFeatures,(unsigned long long)fp3.bufferFeatures,(fp3.linearTilingFeatures|fp3.optimalTilingFeatures|fp3.bufferFeatures)?"true":"false");
 }fputc(']',out);
 VkPhysicalDeviceMemoryProperties memory;
 ((PFN_vkGetPhysicalDeviceMemoryProperties)get(instance,"vkGetPhysicalDeviceMemoryProperties"))(phys,&memory);
 fprintf(out,",\"memory\":{\"memoryTypeCount\":%u,\"memoryTypes\":[",memory.memoryTypeCount);
 for(unsigned i=0;i<memory.memoryTypeCount;i++) {if(i)fputc(',',out);fprintf(out,"{\"propertyFlags\":%u,\"heapIndex\":%u}",memory.memoryTypes[i].propertyFlags,memory.memoryTypes[i].heapIndex);}
 fprintf(out,"],\"memoryHeapCount\":%u,\"memoryHeaps\":[",memory.memoryHeapCount);
 for(unsigned i=0;i<memory.memoryHeapCount;i++) {if(i)fputc(',',out);fprintf(out,"{\"flags\":%u,\"size\":\"0x%llx\"}",memory.memoryHeaps[i].flags,(unsigned long long)memory.memoryHeaps[i].size);}fputs("]}",out);
 PFN_vkGetPhysicalDeviceQueueFamilyProperties qp=(PFN_vkGetPhysicalDeviceQueueFamilyProperties)get(instance,"vkGetPhysicalDeviceQueueFamilyProperties");
 uint32_t qc=0;qp(phys,&qc,NULL);VkQueueFamilyProperties *q=calloc(qc,sizeof(*q));qp(phys,&qc,q);
 fputs(",\"queues\":[",out);
 for(unsigned i=0;i<qc;i++) {if(i)fputc(',',out);fprintf(out,"{\"queueFlags\":%u,\"queueCount\":%u,\"timestampValidBits\":%u,\"minImageTransferGranularity\":{\"width\":%u,\"height\":%u,\"depth\":%u},\"supportsPresent\":false}",q[i].queueFlags,q[i].queueCount,q[i].timestampValidBits,q[i].minImageTransferGranularity.width,q[i].minImageTransferGranularity.height,q[i].minImageTransferGranularity.depth);}fputc(']',out);
 fputs(",\"layers\":[],\"profiles\":[],\"surfacecapabilites\":{\"validSurface\":false}",out);
 fputs(",\"platformdetails\":{\"ro.product.model\":",out);prop("ro.product.model");fputs(",\"ro.product.manufacturer\":",out);prop("ro.product.manufacturer");fputc('}',out);
 fputs(",\"environment\":{\"name\":\"Android\",\"version\":",out);prop("ro.build.version.release");
 fputs(",\"architecture\":\"arm64\",\"ostype\":2,\"submitter\":\"Quasar\",\"reportversion\":\"4.2\",\"appversion\":\"Quasar headless collector 1.0\",\"comment\":\"Experimental Quasar MAGELLAN for Xclipse 940, queried directly from the Android ICD. Headless: surface/presentation and profiles not evaluated. Dynamic pointer extension properties omitted. This report does not claim CTS certification.\"}}\n",out);
 if(fclose(out)) return 1;
 fprintf(stderr,"report=COMPLETE device=%s api=%u extensions=%u\n",p.properties.deviceName,p.properties.apiVersion,extension_count);
 ((PFN_vkDestroyInstance)get(instance,"vkDestroyInstance"))(instance,NULL);
 return 0;
}
'''
args.output.parent.mkdir(parents=True, exist_ok=True)
args.output.write_text(code)
print(f'collector structures={len(needed)} extension_structures={len(extensions)} formats={len(formats)}')
