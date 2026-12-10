# PyInstaller: the converter as an app (the kit is put beside it afterwards: .github/workflows/converter.yml)
import ast, glob, os, sys
need = set()      # what 3dsrecomp's tools import: they are run from the kit, where PyInstaller does not look
for f in glob.glob(os.path.join(SPECPATH, '..', 'kit', 'src', 'tools', '**', '*.py'), recursive=True):
    with open(f, encoding='utf-8') as t:
        for n in ast.walk(ast.parse(t.read())):
            need |= {x.name for x in n.names} if isinstance(n, ast.Import) else {n.module} if isinstance(n, ast.ImportFrom) and n.module else set()
need = sorted(m for m in need if m.split('.')[0] in sys.stdlib_module_names)
a = Analysis(['app.py'], pathex=[SPECPATH], hiddenimports=need + ['runpy'])
pyz = PYZ(a.pure)
opts = [('X utf8', None, 'OPTION')]
name = 'Ocarina 3D Converter'
exe = EXE(pyz, a.scripts, opts, exclude_binaries=True, name=name, console=False, target_arch=None)
parts = [exe]
if sys.platform == 'win32':
    parts.append(EXE(pyz, a.scripts, opts, exclude_binaries=True, name='tool', console=True))
coll = COLLECT(*parts, a.binaries, a.datas, name=name)
if sys.platform == 'darwin':
    app = BUNDLE(coll, name=name + '.app', bundle_identifier='io.github.aynthor-recomps.oot3d-converter',
                 info_plist={'NSHighResolutionCapable': True, 'LSMinimumSystemVersion': '13.0'})
