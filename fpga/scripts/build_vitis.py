"""Run: vitis.bat -s G:/fpga/scripts/build_vitis.py
Create a new workspace with the new XSA; leave the supplied projects intact.
"""
from pathlib import Path
import vitis

root = Path(__file__).absolute().parent.parent
workspace = root / 'build' / 'vitis'
xsa = root / 'build' / 'detector_notificaciones.xsa'
if not xsa.exists():
    raise RuntimeError('Build the Vivado XSA first.')
client = vitis.create_client()
client.set_workspace(str(workspace))
if (workspace/'plataforma_gas'/'vitis-comp.json').exists():
    platform = client.get_component(name='plataforma_gas')
else:
    platform = client.create_platform_component(name='plataforma_gas', hw_design=str(xsa),
        os='standalone', cpu='ps7_cortexa9_0', domain_name='standalone_ps7_cortexa9_0')
platform.build()
xpfm = workspace/'plataforma_gas'/'export'/'plataforma_gas'/'plataforma_gas.xpfm'
if (workspace/'detector_hibrido'/'vitis-comp.json').exists():
    app = client.get_component(name='detector_hibrido')
else:
    app = client.create_app_component(name='detector_hibrido', platform=str(xpfm),
        domain='standalone_ps7_cortexa9_0', template='empty_application')
sources = root/'vitis'/'src'
app.import_files(from_loc=str(sources), files=[p.name for p in sources.iterdir() if p.suffix in ('.c','.h')], dest_dir_in_cmp='src')
app.build()
vitis.dispose()
print('Vitis build finished. Inspect detector_hibrido/build/detector_hibrido.elf.')
