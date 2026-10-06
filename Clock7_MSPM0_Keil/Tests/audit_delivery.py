from pathlib import Path
import re,json,hashlib,xml.etree.ElementTree as E
root=Path(__file__).resolve().parents[1]
h=(root/'Config/ti_msp_dl_config.h').read_text();cfg=(root/'Config/config.syscfg').read_text()
expected=[['PC2','PC3','PC4','PC5'],['PC0','PC1','PA28','PA31'],['PA14','PA17','PB26','PB28'],['PB29','PB30','PC6','PC7']]
pins=[]
for axis,group in enumerate(expected):
 for i,pin in enumerate(group,1):
  name=f'MOTOR_M{axis}_IN{i}'
  assert re.search(r'#define '+name+r'_PORT\s+\(GPIO'+pin[1]+r'\)',h),name
  assert re.search(r'#define '+name+r'_PIN\s+\(DL_GPIO_PIN_'+pin[2:]+r'\)',h),name
  pins.append(pin)
assert len(pins)==len(set(pins))==16
assert re.search(r'#define CPUCLK_FREQ\s+80000000',h)
assert '0x00002000' in (root/'Project/startup_mspm0g351x_uvision.s').read_text()
assert '0 Error(s), 0 Warning(s)' in (root/'Output/build.log').read_text()
assert (root/'Tests/test_results.txt').read_text().startswith('PASS:')
project=E.parse(root/'Project/Clock7.uvprojx')
for node in project.iter('FilePath'):
 file=root/'Project'/node.text
 assert file.exists(),str(file)
 assert root.resolve() in file.resolve().parents,str(file)
base=0;addresses=[];records=0
for line in (root/'Output/Clock7.hex').read_text().splitlines():
 assert line.startswith(':');d=bytes.fromhex(line[1:]);assert sum(d)%256==0 and len(d)==d[0]+5
 typ=d[3];offset=int.from_bytes(d[1:3],'big')
 if typ==4:base=int.from_bytes(d[4:6],'big')<<16
 elif typ==2:base=int.from_bytes(d[4:6],'big')<<4
 elif typ==0:
  assert base+offset+d[0]<=0x7F800,'Hex overlaps configuration or other memory'
  addresses.extend(range(base+offset,base+offset+d[0]));records+=1
mp=(root/'Output/Clock7.map').read_text();assert re.search(r'DL_FlashCTL_executeCommandFromRAM\s+0x2020',mp)
result={'board':'MSPM0G3519 V2.0 LQFP80 + EVM_MSPM0 V2.0','compiler':'Arm Compiler 6.24','build':'0 errors, 0 warnings','motor_pins':pins,'hex_payload_bytes':len(addresses),'hex_last_address':hex(max(addresses)),'hex_sha256':hashlib.sha256((root/'Output/Clock7.hex').read_bytes()).hexdigest(),'reserved_flash':['0x7F800-0x7FBFF','0x7FC00-0x7FFFF'],'stack_bytes':8192,'all_project_sources_within_package':True,'host_test_result':(root/'Tests/test_results.txt').read_text().strip(),'hardware_flashed':False,'hardware_tested':False}
(root/'Output/delivery_validation.json').write_text(json.dumps(result,indent=2),encoding='utf-8');print(json.dumps(result,ensure_ascii=False,indent=2))
