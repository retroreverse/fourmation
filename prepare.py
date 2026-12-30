"""Stage the inputs of the DPIFOUR.DLL (FOURmation 2.1, The Major BBS 6 DOS) build in obj/ and ref/.

The sources come from SRC/ (UTF-8 there, code page 437 for the compiler).  Compiler options are those of the Major BBS
6.2 SDK's MAKDLL.CFG, link options those of its link step.  Every other input is a genuine vendor file that DOS reads
from the build kit (K:, see dos.py).
"""
import io, zipfile
from hashlib import sha256
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC, OBJ, REF = HERE / 'SRC', HERE / 'obj', HERE / 'ref'
ARCHIVE = Path.home().joinpath('Claude/ibw/bbs/software/MAJORBBS-WORLDGROUP/2 Modules/Games/FOURmation/'
               'FOURmation unknown (1994-05-13) DOS.zip')
DLL, MSGFILE = 'DPIFOUR.DLL', 'DPIFOUR.MSG'
ARCHIVE_SHA = '898f5fc4e5ccb9e98a136f40db049925f54b1450091b86ffa9fc107776e03748'
SHA = '300a9abd5615b9c03d21d024576c5519411d4983229f54af61454983868c87de'
OBJECTS = ['DPIFOUR']
CFG = ['-2 -P-c -d -mh! -h -Tt', '-O -DTSC_C -DPHARLAP -K -c', '-O -Ob -Oe -Os -k- -Ol -Op',
       '-weas -wpin -wamb -wamp -wdef -wnod -w-pro', '-wstv -wuse -wcln -wsig -wucp -g255',
       r'-I.;K:\BBSV6\SRC;K:\BC31\INCLUDE;K:\RUN286\INC']
START = r'K:\RUN286\BC3\LIB\C0PHDLL K:\RUN286\BC3\LIB\FPDMY'
LIBS = [r'K:\RUN286\BC3\LIB\PHAPI', r'K:\BC31\LIB\MATHH', r'K:\BBSV6\DLIB\GALIMP', r'K:\BBSV6\DLIB\GSBLIMP']


def member(name):
    """One file straight from the release archive (read only): it stands in the archive's inner DPIFOUR6.ZIP."""
    data = ARCHIVE.read_bytes()
    assert sha256(data).hexdigest() == ARCHIVE_SHA, 'not the FOURmation 2.1 archive'
    outer = zipfile.ZipFile(io.BytesIO(data))
    inner = next(n for n in outer.namelist() if n.upper().endswith('DPIFOUR6.ZIP'))
    return zipfile.ZipFile(io.BytesIO(outer.read(inner))).read(name)


def put(name, lines):
    (OBJ / name).write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def main():
    """Fill ref/ and obj/: the original, sources with DOS line ends, the release's message file, batch files."""
    REF.mkdir(exist_ok=True)
    original = member(DLL)
    assert sha256(original).hexdigest() == SHA, 'not the FOURmation 2.1 DLL'
    (REF / DLL).write_bytes(original)
    (OBJ / MSGFILE).write_bytes(member(MSGFILE))         # BBSMSX makes the message numbers, DPIFOUR.H, of it
    for f in SRC.iterdir(): (OBJ / f.name).write_bytes(f.read_text('utf-8').replace('\n', '\r\n').encode('cp437'))
    put('CC.CFG', CFG)
    put('BUILD.LNK', [START + ' +'] + [o + ' +' for o in OBJECTS[:-1]] + [
        OBJECTS[-1], DLL, 'DPIFOUR.MAP', ' '.join(LIBS) + ' /Twd /s /n', 'DPIFOUR.DEF'])
    put('RUN.BAT', ['@echo off', r'path k:\bc31\bin', r'k:\bbsv6\bbsmsx DPIFOUR > MSX.LOG'] +
        [f'bcc +CC.CFG {o}.C > {o}.LOG' for o in OBJECTS] +
        ['tlink @BUILD.LNK > LINK.LOG', 'if errorlevel 1 goto done', 'echo ok > LINK.OK', ':done', 'exit'])
