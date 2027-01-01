import argparse, importlib.util, os, shutil, sys, tempfile

Here = os.path.dirname(os.path.abspath(__file__))
Root = os.path.dirname(Here)
Options = argparse.ArgumentParser(description='Runs p3toml.irx and the example on the IOP of the SDK simulator.')
Options.add_argument('--sdk', required=True, help='PS2-IRX-ME at commit caa2a6f, after make: the last one with the Python simulator')
Options.add_argument('--build', default=f'{Root}/build', help='folder with p3toml.irx and tomlexample.irx')
Args = Options.parse_args()
Spec = importlib.util.spec_from_file_location('sim', f'{Args.sdk}/test/sim.py')
Sim = importlib.util.module_from_spec(Spec)
Spec.loader.exec_module(Sim)
Failed = 0

class Iop(Sim.Machine):
    def __init__(Self, Host, Full=0):
        super().__init__(Host)
        Self.Heap, Self.Full, Self.Count = {}, Full, 0

    def istep(Self, Thread):
        Import = Self.imp.get(Thread.pc)
        if Import not in (('ioman', 8), ('sysmem', 4), ('sysmem', 5), ('loadcore', 11)): return super().istep(Thread)
        A0, A1, A2 = Thread.r[4:7]
        if Import == ('ioman', 8): Thread.r[2] = Self.fds[A0].seek(Sim.s32(A1), A2)
        elif Import == ('loadcore', 11):
            Library = Self.libs.get(bytes(Self.iopmem[A0 + 12:A0 + 20]).rstrip(b'\0').decode())
            Thread.r[2] = Library + 20 if Library and Self.iopmem[Library + 9] == Self.iopmem[A0 + 9] else 0
        elif Import == ('sysmem', 4):
            Self.Count += 1
            Thread.r[2] = 0 if Self.Count == Self.Full else Self.ialloc(A1)
            if Thread.r[2]: Self.Heap[Thread.r[2]] = A1
        else: Thread.r[2] = 0; del Self.Heap[A0]
        for Register in [1, *range(3, 16), 24, 25]: Thread.r[Register] = 0xDEAD0000 | Register
        Thread.pc = Thread.r[31]; Thread.npc = Thread.pc + 4

    def Load(Self, File):
        Ended = []
        Thread = Self.inew(0, 0x1000, 8)
        Self.iready(Thread); Thread.pc = Thread.npc = Self.RET
        Self.icall_module(Thread, f'host:irxme/p3fes/{File}', b'', lambda Id, Value: Ended.append(Value))
        while not Ended: Self.istep(Thread)
        Thread.state = 'dead'
        return Ended[0] & 3

def Run(Data, Full=0, Parser=True):
    with tempfile.TemporaryDirectory() as Host:
        os.makedirs(f'{Host}/irxme/p3fes')
        for File in (f'{Args.build}/p3toml.irx', f'{Args.build}/tomlexample.irx'): shutil.copy(File, f'{Host}/irxme/p3fes')
        if Data is not None: open(f'{Host}/irxme/p3fes/example.toml', 'wb').write(Data)
        New = Iop(Host, Full)
        Stays, Leaves = New.Load('p3toml.irx') if Parser else 0, New.Load('tomlexample.irx')
        return ''.join(New.log).splitlines(), New.Heap, Stays == 0 and Leaves == 1

def Check(Name, Data, Want, Full=0, Parser=True):
    global Failed
    Log, Heap, Residency = Run(Data, Full, Parser)
    Passed = all(Line in Log for Line in Want) and not Heap and Residency
    Failed += not Passed
    print(('PASS ' if Passed else 'FAIL ') + Name + ('' if Passed else '\n     ' + '\n     '.join(Log)))

Path = '[p3toml] host:irxme/p3fes/example.toml'
Defaults = ['[example] name nobody', '[example] enabled 0', '[example] volume 50', '[example] address 0', '[example] speed bits 3f800000', '[example] has loop 0', '[example] list has -1']
Sample = open(f'{Root}/example/tomlexample/example.toml', 'rb').read()
Check('sample file', Sample, ['[example] name night drive', '[example] enabled 1', '[example] volume 80', '[example] address 5d4014', '[example] speed bits 3fa00000', '[example] list has 3', '[example] item 1000', '[example] item 1001', '[example] item 2005'])
Check('sample file with Windows line ends', Sample.replace(b'\n', b'\r\n'), ['[example] volume 80', '[example] item 2005'])
Check('file is missing', None, [Path + ': file not found, using defaults', *Defaults])
Check('file is empty', b'', Defaults)
Check('file is broken', b'enabled = true\nname = "open', [Path + ' line 2: string is not closed, using defaults', *Defaults])
Check('file is not text', bytes(range(256)) * 4, [Path + ' line 1: expected a name, using defaults', *Defaults])
Check('file is too large', b'#' * 0x8001, [Path + ': file is larger than 32 KB, using defaults', *Defaults])
Check('largest file that fits', Sample + b'#' * (0x8000 - len(Sample)), ['[example] volume 80'])
Check('no memory for the text', Sample, [Path + ': not enough IOP memory, using defaults', *Defaults], 1)
Check('no memory for the settings', Sample, [Path + ': not enough IOP memory, using defaults', *Defaults], 2)
Check('wrong types', b'name = 5\nenabled = "yes"\n[tracks]\nvolume = 1.5\nlist = 3', [Path + ' line 1: name must be text in quotes, using the default', Path + ' line 2: enabled must be true or false, using the default', Path + ' line 4: tracks.volume must be a whole number, using the default', Path + ' line 5: tracks.list must be a list, using the default', *Defaults])
Check('unused setting', b'nmae = "x"', [Path + ' line 1: nmae is not a known setting', *Defaults])
Check('p3toml.irx is missing', Sample, [Path + ': p3toml.irx is not loaded, using defaults', *Defaults], Parser=False)
print('all passed' if not Failed else f'{Failed} failed')
sys.exit(bool(Failed))
