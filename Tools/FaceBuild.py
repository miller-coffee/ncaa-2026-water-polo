"""Rebuild home cap 4's two materials using a single editor session."""
from pathlib import Path
import runpy
import unreal as ue
directory=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
for script in ['FourSkin.py','FourDetail.py']:
    runpy.run_path(str(directory / script))
