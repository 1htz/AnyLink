from pathlib import Path
import hashlib, subprocess as sp, os, zlib, shutil, zipfile
os.chdir(Path(__file__).parent)
P=Path
build=P('build')
build.mkdir(exist_ok=True)
deps=P(os.getenv('F103_DEPS','deps'))
source=P('../hid5/build')
boot=(source/'boot.bin').read_bytes()
if len(boot)!=5616 or hashlib.sha256(boot).hexdigest()!='ac89fdce1b74b44150e637e46ab690ac2daae228499422255aedbb9fcecefb5e':
    raise ValueError('HID.5 mismatch')
pages=boot.ljust(5632,b'\xff')
(build/'pages.bin').write_bytes(pages)
(build/'image.h').write_text('static const uint32_t page_crc[22]={'+','.join(hex(zlib.crc32(pages[i:i+256])) for i in range(0,5632,256))+'};\n')
tiny=str(deps/'tinyusb-0.19.0/src')
sources=['src/board.c','src/usb.c','src/probe.c']+[tiny+'/'+s+'.c' for s in
    ['tusb','common/tusb_fifo','device/usbd','device/usbd_control','class/hid/hid_device','portable/st/stm32_fsdev/dcd_stm32_fsdev']]
elf='build/probe.elf'
sp.run(['arm-none-eabi-gcc','-mcpu=cortex-m3','-mthumb','-std=gnu11','-Os','-flto','-ffunction-sections','-fdata-sections','-fno-builtin','-Wall','-DSTM32F103x6','-Isrc','-Ibuild','-I'+tiny,'-I'+str(deps)+'/cmsis-device-f1-4.3.5/Include','-I'+str(deps)+'/CMSIS_6-6.1.0/CMSIS/Core/Include','-nostartfiles','--specs=nano.specs','-Tsrc/f103.ld','-Wl,--gc-sections,-Map=build/probe.map',*sources,'-o',elf],check=True)
sp.run(['arm-none-eabi-size',elf],check=True)
for fmt,out in [('ihex','build/ANILINK-F103-HID5.hex'),('binary','build/probe.bin')]:
    sp.run(['arm-none-eabi-objcopy','-O',fmt,elf,out],check=True)
print('HEX SHA256',hashlib.sha256(P('build/ANILINK-F103-HID5.hex').read_bytes()).hexdigest())
