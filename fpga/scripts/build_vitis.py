"""Build the Cortex-A9 application with Vitis 2025.2."""
from os import environ
from pathlib import Path

import vitis

fpga = Path(__file__).absolute().parent.parent
delivery = fpga.parent / "entrega"
variant = environ.get("GASGUARD_VARIANT", "digital").lower()
if variant not in {"digital", "servo"}:
    raise ValueError("GASGUARD_VARIANT must be 'digital' or 'servo'.")

if variant == "servo":
    build = fpga / "build_servo"
    supplied_xsa = delivery / "servo" / "detector_servo.xsa"
else:
    build = fpga / "build"
    supplied_xsa = delivery / "detector_notificaciones.xsa"

generated_xsa = build / supplied_xsa.name
xsa = generated_xsa if generated_xsa.is_file() else supplied_xsa
if not xsa.is_file():
    raise FileNotFoundError(f"Hardware export for {variant} not found: {xsa}")

workspace = build / "vitis"
platform_name = "plataforma_gas"
application_name = "detector_hibrido"
domain = "standalone_ps7_cortexa9_0"
platform_dir = workspace / platform_name
application_dir = workspace / application_name
sources = fpga / "vitis" / "src"
source_names = sorted(
    path.name for path in sources.iterdir()
    if path.is_file() and path.suffix in {".c", ".h"}
)

client = vitis.create_client()
try:
    client.set_workspace(str(workspace))
    if (platform_dir / "vitis-comp.json").is_file():
        platform = client.get_component(name=platform_name)
        platform.update_hw(hw_design=str(xsa))
    else:
        platform = client.create_platform_component(
            name=platform_name,
            hw_design=str(xsa),
            os="standalone",
            cpu="ps7_cortexa9_0",
            domain_name=domain,
        )
    # Vitis 2025.2 devuelve 0 al finalizar correctamente.
    if platform.build() != 0:
        raise RuntimeError(f"Vitis could not build the platform for {xsa}")
    xpfm = platform_dir / "export" / platform_name / f"{platform_name}.xpfm"
    if not xpfm.is_file():
        raise RuntimeError(f"Vitis did not generate {xpfm}")

    if (application_dir / "vitis-comp.json").is_file():
        app = client.get_component(name=application_name)
    else:
        app = client.create_app_component(
            name=application_name,
            platform=str(xpfm),
            domain=domain,
            template="empty_application",
        )
    app.import_files(from_loc=str(sources), files=source_names, dest_dir_in_cmp="src")
    if app.build() != 0:
        raise RuntimeError("Vitis could not build the Cortex-A9 application")
    elf = application_dir / "build" / f"{application_name}.elf"
    if not elf.is_file():
        raise RuntimeError(f"Vitis did not generate {elf}")
    print(f"XSA: {xsa}")
    print(f"ELF: {elf}")
finally:
    vitis.dispose()
