import copy, ctypes, difflib, math, os, random, struct, subprocess, sys, tempfile, tomllib

Here = os.path.dirname(os.path.abspath(__file__))
Root = os.path.dirname(Here)
if 'LD_PRELOAD' not in os.environ:
    Libraries = [subprocess.run(['gcc', f'-print-file-name={Name}'], capture_output=True, text=True).stdout.strip() for Name in ('libasan.so', 'libubsan.so')]
    os.execve(sys.executable, [sys.executable, *sys.argv], {**os.environ, 'LD_PRELOAD': ' '.join(Libraries), 'ASAN_OPTIONS': 'detect_leaks=0'})
sys.path.insert(0, Here)
sys.dont_write_bytecode = True
from TestParser import Good

Path, Copy = b'host:irxme/p3fes/mod.toml', b'host:irxme/p3fes/mod.toml.new'
Int, Bool, Float = 4, 5, 6
Failed = 0

def Build():
    Out = os.path.join(tempfile.mkdtemp(), 'save.so')
    Sources = [f'{Root}/{Name}.c' for Name in ('main', 'file', 'save', 'toml')] + [f'{Here}/host/Files.c']
    subprocess.run(['gcc', '-shared', '-fPIC', '-Wall', '-Wextra', '-Werror', '-Wno-clobbered', '-g', '-fsigned-char', '-fno-builtin', '-D_start=plugin_start', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', f'-I{Here}/host', f'-I{Root}/include', f'-I{Root}', *Sources, '-o', Out], check=True)
    Tool = ctypes.CDLL(Out)
    Tool.FsLog.restype = ctypes.c_char_p
    return Tool

Tool = Build()
def Check(Name, Passed, Info=''):
    global Failed
    Failed += not Passed
    print(('PASS ' if Passed else 'FAIL ') + Name + (f'\n     {Info}' if not Passed else ''))

def Get(Name=Path):
    Buffer = ctypes.create_string_buffer(0x10000)
    Size = Tool.FsGet(Name, Buffer)
    return None if Size < 0 else Buffer.raw[:Size]

def Put(Data, Name=Path, Locked=0):
    if Data is not None: Tool.FsPut(Name, Data, len(Data), Locked)

def Save(Key, Type, Value, Limit=-1, How=0, Memory=-1):
    if Type == Float: Value = struct.unpack('<i', struct.pack('<f', Value))[0]
    return Tool.Save(Path, Key.encode(), Type, ctypes.c_int(Value), Limit, How, Memory)

def Open(Key):
    Value = ctypes.c_int(0)
    Type = Tool.Open(Path, Key.encode(), ctypes.byref(Value))
    return Type, struct.unpack('<f', struct.pack('<i', Value.value))[0] if Type == Float else Value.value

def Load(Data): return tomllib.loads(Data.decode().removeprefix('\ufeff'))

def With(Tree, Key, Value):
    Tree = copy.deepcopy(Tree); Node = Tree; *Tables, Last = Key.split('.')
    for Name in Tables: Node = Node[int(Name)] if isinstance(Node, list) else Node.setdefault(Name, {})
    Node[int(Last) if isinstance(Node, list) else Last] = Value
    return Tree

def Same(A, B):
    if isinstance(A, dict): return isinstance(B, dict) and A.keys() == B.keys() and all(Same(A[Key], B[Key]) for Key in A)
    if isinstance(A, list): return isinstance(B, list) and len(A) == len(B) and all(map(Same, A, B))
    if isinstance(A, float): return isinstance(B, float) and abs(struct.unpack('<i', struct.pack('<f', A))[0] - struct.unpack('<i', struct.pack('<f', B))[0]) <= 1
    return type(A) is type(B) and A == B

def Keys(Tree, Before=()):
    for Name, Value in (Tree.items() if isinstance(Tree, dict) else enumerate(Tree)):
        yield '.'.join((*Before, str(Name))), Value
        if isinstance(Value, (dict, list)): yield from Keys(Value, (*Before, str(Name)))

def KeepsRest(Old, New):
    Removed = [Line[2:] for Line in difflib.ndiff(Old.splitlines(), New.splitlines()) if Line.startswith('- ')]
    return len(Removed) <= 1 and Old.count('#') == New.count('#')

def TypeOf(Value): return Bool if type(Value) is bool else Int if type(Value) is int else Float if type(Value) is float else None

def Edited(Text, Key, Type, Value):
    Tool.FsClear(); Put(Text.encode())
    Result = Save(Key, Type, Value)
    return Result, Get().decode(), Tool.FsLog().decode()

def Exact():
    Head = '# my mod\n\n[sound] # loudness\nvolume = 80   # percent\nmute = false\n\n[screen]\nwide = true\n'
    for Name, Key, Type, Value, Before, After in (
        ('number keeps its comment', 'sound.volume', Int, 5, Head, Head.replace('80 ', '5 ')),
        ('true and false', 'sound.mute', Bool, 1, Head, Head.replace('mute = false', 'mute = true')),
        ('new setting joins its table', 'sound.bass', Int, 3, Head, Head.replace('mute = false\n', 'mute = false\nbass = 3\n')),
        ('new setting without a table goes above the first one', 'speed', Float, 1.5, Head, Head.replace('[sound]', 'speed = 1.5\n\n[sound]')),
        ('new table goes to the end', 'video.size', Int, 2, Head, Head + '\n[video]\nsize = 2\n'),
        ('dotted names', 'a.c', Int, 2, 'a.b = 1', 'a.b = 1\na.c = 2\n'),
        ('list item', 'l.1', Int, 9, 'l = [1, 2, 3] # x', 'l = [1, 9, 3] # x'),
        ('Windows line ends', 'a.d', Int, 2, 'x = 1\r\n[a]\r\nb = 1', 'x = 1\r\n[a]\r\nb = 1\r\nd = 2\r\n'),
        ('empty file', 'a.b', Bool, 0, '', '[a]\nb = false\n'),
        ('name with a space', 'my table.my key', Int, 1, '', '["my table"]\n"my key" = 1\n')):
        Result, Got, Log = Edited(Before, Key, Type, Value)
        Check(Name, Result == 1 and Got == After and not Log and Get(Copy) is None, repr((Result, Got, Log)))
    for Name, Key, Type, Before, Says in (
        ('refuses another kind of value', 'a', Int, 'a = "text"', 'another kind'), ('refuses a table', 'a', Int, '[a]', 'another kind'), ('refuses a setting under a value', 'a.b', Int, 'a = 1', 'no table'),
        ('refuses a new list item', 'a.3', Int, 'a = [1]', 'no table'), ('refuses a file with a mistake', 'a', Int, 'a = 1\nb = ', 'line 2'), ('refuses an empty name', 'a..b', Int, '', 'empty'), ('refuses a long name', 'k' * 101, Int, '', '100'),
        ('refuses a quote in a name', 'a"b', Int, '', 'character'), ('refuses a file that would grow past 32 KB', 'z', Int, '#' * 0x7FFE, '32 KB')):
        Result, Got, Log = Edited(Before, Key, Type, 7)
        Check(Name, Result == 0 and Got == Before and Says in Log and Get(Copy) is None and Tool.FsState(0) == 0, repr((Result, Got[:80], Log)))

def Missing():
    Tool.FsClear()
    Check('missing file is created', Save('sound.volume', Int, 7) == 1 and Get() == b'[sound]\nvolume = 7\n' and Get(Copy) is None, Get())
    Tool.FsClear(); Put(b'a = 1', Locked=1)
    Check('a file that exists but cannot be read is left alone', Save('b', Int, 1) == 0 and Get() == b'a = 1', Get())
    Tool.FsClear(); Put(b'a = 1', Locked=2)
    Check('read-only file: nothing changes and no copy stays', Save('a', Int, 2) == 0 and Get() == b'a = 1' and Get(Copy) is None and Open('a') == (Int, 1), Get())
    Worked = []
    for Memory in range(8):
        Tool.FsClear(); Put(b'a = 1')
        Worked.append(Save('a', Int, 2, Memory=Memory))
        if Tool.FsState(0) or Tool.FsState(2) or Get() != (b'a = 2' if Worked[-1] else b'a = 1'): Worked.append('bad')
    Check('no memory at any point: nothing changes, nothing leaks', Worked == [0] * 5 + [1] * 3, Worked)

def Interrupted():
    Before = b'# keep\nother = 12345\n[sound]\nvolume = 80 # loud\n'
    for How, Name in ((0, 'emulator closed'), (1, 'disk error')):
        Seen, Wrong, Steps = set(), [], 0
        while True:
            Tool.FsClear(); Put(Before)
            Result = Save('sound.volume', Int, 1234567, Steps, How)
            if Result == 1 and Tool.FsState(1) != 0: break
            Volume, Other = Open('sound.volume'), Open('other')
            Seen.add(Volume[1])
            if Volume not in ((Int, 80), (Int, 1234567)) or Other != (Int, 12345) or b'# keep' not in Get() or Get(Copy) is not None: Wrong.append((Steps, Volume, Other, Get(), Get(Copy)))
            Steps += 1
            if Steps > 2000: Wrong.append('no end'); break
        Check(f'{Name} at each of {Steps} steps: the next start has the old or the new value', not Wrong and Seen == {80, 1234567}, Wrong[:2])
    Tool.FsClear(); Put(b'a = 1'); Put(b'a = 2\n# p3tom', Copy)
    Check('an unfinished copy is ignored and removed', Open('a') == (Int, 1) and Get(Copy) is None)

def RandomValue(Random, Type):
    if Type == Bool: return Random.random() < 0.5
    if Type == Int: return Random.choice([0, 1, -1, 2147483647, -2147483648, Random.randint(-999, 999), Random.randint(-2 ** 31, 2 ** 31 - 1)])
    return struct.unpack('<f', struct.pack('<f', Random.choice([0.0, -0.0, 1.0, 0.1, 1e10, 3.4e38, 1.2e-38, 1e-4, Random.uniform(-100, 100), Random.uniform(-1e6, 1e6), Random.randint(-9999, 9999) / 100])))[0]

def Mixed(Count):
    Random, Wrong, Saved, Refused = random.Random(3), [], 0, 0
    for Number in range(Count):
        Tool.FsClear()
        Text = Random.choice(Good)
        if Random.random() < 0.3: Text = Text.replace('\r\n', '\n').replace('\n', '\r\n')
        Put(Text.encode())
        for _ in range(Random.randint(1, 5)):
            Old = Get().decode(); Tree = Load(Old.encode())
            Known = [(Key, Value) for Key, Value in Keys(Tree) if TypeOf(Value)]
            if Known and Random.random() < 0.5:
                Key, Was = Random.choice(Known); Type = TypeOf(Was); Wanted = True
            else:
                Tables = [''] + [Key + '.' for Key, Value in Keys(Tree) if isinstance(Value, dict)]
                Key = Random.choice(Tables) + '.'.join(Random.choice(['a', 'b', 'c', 'new', 'x y', 'z-1']) for _ in range(Random.randint(1, 3))); Type = Random.choice([Int, Bool, Float])
                try: Exists = {Name: Value for Name, Value in Keys(Tree)}.get(Key); With(Tree, Key, 1); Wanted = Exists is None or TypeOf(Exists) == Type
                except (TypeError, ValueError, AttributeError, KeyError, IndexError): Wanted = False
            Value = RandomValue(Random, Type)
            Result = Save(Key, Type, int(Value) if Type == Bool else Value)
            New = Get().decode()
            Saved += Result == 1; Refused += Result == 0
            Problem = None
            if bool(Result) != Wanted: Problem = 'wrong answer'
            elif not Result: Problem = None if New == Old else 'changed anyway'
            else:
                try:
                    if not Same(With(Tree, Key, Value), Load(New.encode())): Problem = 'other content'
                except tomllib.TOMLDecodeError as Error: Problem = str(Error)
                if not Problem and not KeepsRest(Old, New): Problem = 'touched other lines'
                if not Problem and Open(Key) != (Type, int(Value) if Type == Bool else Value): Problem = 'reads back differently'
            if Get(Copy) is not None or Tool.FsState(0) or Tool.FsState(2): Problem = 'left something behind'
            if Problem: Wrong.append((Problem, Old, Key, Type, Value, New, Tool.FsLog())); break
    Check(f'{Saved} random saves and {Refused} refusals compared with tomllib', not Wrong and Saved and Refused, '\n     '.join(map(repr, Wrong[:3])))

def Floats(Count):
    Random, Wrong, Off, Longest = random.Random(5), [], 0, 0
    Plain = {0.1: '0.1', 1.5: '1.5', -0.25: '-0.25', 80.0: '80.0', 0.001: '0.001', 1e9: '1.0e9', 123456.0: '123456.0', 3.14159: '3.14159', 1e-5: '1.0e-5', 16777216.0: '16777216.0', 0.0: '0.0', 100.0: '100.0'}
    for Value, Text in Plain.items():
        Got = Edited('', 'f', Float, Value)[1]
        if Got != f'f = {Text}\n': Wrong.append((Value, Got))
    for _ in range(Count):
        Bits = Random.getrandbits(32) if Random.random() < 0.5 else struct.unpack('<I', struct.pack('<f', Random.uniform(-1000, 1000)))[0]
        Value = struct.unpack('<f', struct.pack('<I', Bits))[0]
        Result, Text, _ = Edited('', 'f', Float, Value)
        if not math.isfinite(Value):
            if Result: Wrong.append((Value, Text))
            continue
        if abs(Value) < 1.1754944e-38: Value = math.copysign(0.0, Value)
        if not Result or Open('f') != (Float, Value): Wrong.append((hex(Bits), Value, Text)); continue
        Theirs = struct.unpack('<I', struct.pack('<f', float(Text[4:])))[0]
        Distance = abs(Theirs - struct.unpack('<I', struct.pack('<f', Value))[0]); Off += Distance == 1; Longest = max(Longest, len(Text) - 5)
        if Distance > 1: Wrong.append((Value, Text))
    Check(f'{Count} decimal numbers read back exactly ({Off} differ in the last bit for Python, longest is {Longest} characters)', not Wrong, Wrong[:5])

Exact(); Missing(); Interrupted(); Mixed(4000); Floats(20000)
print('all passed' if not Failed else f'{Failed} failed')
sys.exit(bool(Failed))
