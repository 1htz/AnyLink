from pathlib import Path
import hashlib, subprocess as sp, os, zlib, shutil, zipfile
os.chdir(Path(__file__).parent)
P=Path
build=P('build')
build.mkdir(exist_ok=True)
deps=P(os.getenv('F103_DEPS','deps'))
source=P('../hid3/build')
boot=(source/'boot.bin').read_bytes()
if len(boot)!=6300 or hashlib.sha256(boot).hexdigest()!='494165cfac0c896b95db31c6d04aa669551fd85b259e376407b735b87cb49ad8':
    raise ValueError('HID.3 mismatch')
pages=boot.ljust(6656,b'\xff')
(build/'pages.bin').write_bytes(pages)
(build/'image.h').write_text('static const uint32_t page_crc[26]={'+','.join(hex(zlib.crc32(pages[i:i+256])) for i in range(0,6656,256))+'};\n')
tiny=str(deps/'tinyusb-0.19.0/src')
sources=['src/board.c','src/usb.c','src/probe.c']+[tiny+'/'+s+'.c' for s in
    ['tusb','common/tusb_fifo','device/usbd','device/usbd_control','class/hid/hid_device','portable/st/stm32_fsdev/dcd_stm32_fsdev']]
elf='build/probe.elf'
sp.run(['arm-none-eabi-gcc','-mcpu=cortex-m3','-mthumb','-std=gnu11','-Os','-flto','-ffunction-sections','-fdata-sections','-fno-builtin','-Wall','-DSTM32F103x6','-Isrc','-Ibuild','-I'+tiny,'-I'+str(deps)+'/cmsis-device-f1-4.3.5/Include','-I'+str(deps)+'/CMSIS_6-6.1.0/CMSIS/Core/Include','-nostartfiles','--specs=nano.specs','-Tsrc/f103.ld','-Wl,--gc-sections,-Map=build/probe.map',*sources,'-o',elf],check=True)
sp.run(['arm-none-eabi-size',elf],check=True)
for fmt,out in [('ihex','build/ANILINK-F103-HID3.hex'),('binary','build/probe.bin')]:
    sp.run(['arm-none-eabi-objcopy','-O',fmt,elf,out],check=True)
print('HEX SHA256',hashlib.sha256(P('build/ANILINK-F103-HID3.hex').read_bytes()).hexdigest())
