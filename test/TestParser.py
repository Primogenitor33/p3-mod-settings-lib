import os, random, struct, subprocess, sys, tempfile, tomllib

Here = os.path.dirname(os.path.abspath(__file__))
Root = os.path.dirname(Here)
Good = [
    '', '\n\n# only a comment', 'a = 1', 'a=1\r\nb=2\r\n', '\ufeffa = 1', 'a = 0\nb = -0\nc = +7\nd = 1_000\ne = -2147483648\nf = 2147483647',
    'a = 0xDEADBEEF\nb = 0o17\nc = 0b1010\nd = 0xffff_ffff', 'a = true\nb = false # note', '[one]\na = 1\n[one.two]\nb = 2\n[three.four]\nc = 3\n[three]\nd = 4',
    'a.b.c = 1\na.b.d = 2\na.e = 3', '[t]\na.b = 1\na.c = 2\n[t.x]\nd = 1', '[a.b]\nc = 1\n[a]\nb2.d = 1', '"quoted" = 1\n\'single\' = 2\n"with space" = 3',
    's = "tab\\t quote\\" slash\\\\ nl\\n"\nl = \'C:\\path\\n\'\nu = "\\u00e9 \\U0001F600 \\u20AC"\ne = ""\nh = "a # b"', 's = "\u00e9\u20ac"',
    'l = []\nm = [1, 2, 3]\nn = [\n  1, # one\n  2,\n]\no = ["a", true, 1.5]', 'a = 1.5\nb = -0.25\nc = 1e3\nd = 6.02e23\ne = 1.0E-10\nf = 3.14159265358979\ng = 0.1\nh = 16777217.0\ni = 0.0\nj = -0.0\nk = 1_0.2_5',
    '[ spaced . name ]\n a . b = 1', '[a]\n[a.b]\n[c.d]\n[c]', 'a = 1 \t\n\t b = 2', '1 = 2\n-3- = 4\ntrue = false', 'a = [ 1 , ]']
Bad = [
    '[a.b]\nx = 1\n[a]\nb.y = 2', 'a', 'a =', '= 1', 'a = 1 b = 2', 'a = 1\na = 2', '[a]\n[a]', 'a = 1\n[a]', '[a]\nb = 1\n[a.b]', 'a.b = 1\n[a]', 'a = 1\na.b = 2', 'a = "open', "a = 'open", 'a = "bad \\q"',
    'a = "\\uD800"', 'a = "\\u12"', 'a = 01', 'a = 1__0', 'a = _1', 'a = 1_', 'a = 0x', 'a = 0xg', 'a = +0x1', 'a = .5', 'a = 5.', 'a = 1e', 'a = 1.e3', 'a = tru', 'a = truely', 'a = TRUE', 'a = [1 2]', 'a = [1',
    'a = [,]', 'a = [1,,2]', '[a', '[]', '[a.]', '[a] b = 1', 'a b = 1', 'a = "x\ny"', 'a = 1\x00', 'a = "\x01"', '# bad \x01', 'a. = 1', '.a = 1', 'a = 1,', 'a = ]', 'a = 0b2', 'a = 0o8', 'a = --1', 'a = 1.5.2', 'a = 1\rb = 2',
    'a = 0x1.5', 'a = 1e5.5', 'a = 00', 'a = 0_1', 'a = 1._5', 'a = 1_.5', 'a = 1e_5', '[a]]', 'a = yes', 'a = #1', '\ufeff\ufeffa = 1']
Unsupported = [
    '[[a]]\nb = 1', 'a = {b = 1}', 'a = """x"""', "a = '''x'''", 'a = [[1], [2]]', 'a = [{b = 1}]', 'a = 1979-05-27', 'a = 07:32:00', 'a = 1979-05-27T07:32:00Z', 'a = inf', 'a = -nan', 'a = 4294967296',
    'a = 2147483648', 'a = 0x1_0000_0000', 'a = 1e39', '"a.b" = 1', '"" = 1', '"a\\tb" = 1', 'a = "\\u0000"']

def Build():
    Out = os.path.join(tempfile.mkdtemp(), 'dump')
    subprocess.run(['g++', '-std=c++23', '-Wall', '-Wextra', '-Werror', '-g', '-fsigned-char', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', f'-I{Here}/host', f'{Root}/p3toml/toml.cpp', f'{Here}/host/Dump.cpp', '-o', Out], check=True)
    return Out

def Flatten(Value, Key, Out):
    if isinstance(Value, dict):
        for Name, Item in Value.items(): Flatten(Item, Key + [Name], Out)
    elif isinstance(Value, list):
        Out['.'.join(Key)] = ('list', len(Value))
        for Index, Item in enumerate(Value): Flatten(Item, Key + [str(Index)], Out)
    else: Out['.'.join(Key)] = Value

def Expected(Data):
    try: Parsed = tomllib.loads(Data.decode('utf-8').removeprefix('\ufeff'))
    except (tomllib.TOMLDecodeError, UnicodeDecodeError): return None
    Out = {}
    Flatten(Parsed, [], Out)
    return Out

def RunAll(Tool, Cases):
    Answers = []
    with tempfile.TemporaryDirectory() as Folder:
        for Start in range(0, len(Cases), 500):
            Paths = []
            for Index, Data in enumerate(Cases[Start:Start + 500]):
                Paths.append(os.path.join(Folder, str(Index)))
                with open(Paths[-1], 'wb') as File: File.write(Data)
            Run = subprocess.run([Tool, *Paths], capture_output=True)
            if Run.returncode: raise SystemExit(f'parser crashed after {len(Answers) + Run.stdout.count(b"---")} files\n{Run.stderr.decode()}')
            Answers += [ReadDump(Text) for Text in Run.stdout.decode('utf-8', 'replace').split('---\n')[:-1]]
    return Answers

def ReadDump(Text):
    if Text.startswith('ERROR'): return Text.strip()
    Out = {}
    for Line in Text.split('\n')[:-1]:
        Key, Type, Value = Line.rsplit(' ', 2)
        if Type == '1': Out[Key] = ('list', int(Value))
        elif Type == '2': Out[Key] = bytes.fromhex(Value).decode('utf-8', 'replace')
        elif Type == '3': Out[Key] = int(Value)
        elif Type == '4': Out[Key] = bool(int(Value))
        elif Type == '5': Out[Key] = ('float', int(Value) & 0xffffffff)
    return Out

def Same(Want, Got):
    if type(Want) is float:
        if not (isinstance(Got, tuple) and Got[0] == 'float'): return False
        Bits = struct.unpack('<I', struct.pack('<f', Want))[0]
        return abs(Bits - Got[1]) <= 1 or (abs(Want) < 1.1754944e-38 and Got[1] & 0x7fffffff == 0)
    if type(Want) is int: return type(Got) is int and (Want - Got) % (1 << 32) == 0
    return type(Want) is type(Got) and Want == Got

Limits = ('not supported', 'does not fit in 32 bits', 'too large', 'zero byte')
def Check(Data, Got):
    Want = Expected(Data)
    if Want is None: return None if isinstance(Got, str) else f'accepted invalid file: {Got}'
    if isinstance(Got, str): return None if any(Limit in Got for Limit in Limits) else f'rejected valid file: {Got}'
    if Want.keys() != Got.keys(): return f'keys differ: {Want} {Got}'
    Wrong = [Key for Key in Want if not Same(Want[Key], Got[Key])]
    return f'values differ: {[(Key, Want[Key], Got[Key]) for Key in Wrong]}' if Wrong else None

def Main():
    Tool, Failed, Tally = Build(), 0, {'accepted': 0, 'rejected': 0}
    for Name, Cases in (('good', Good), ('bad', Bad), ('unsupported', Unsupported)):
        for Case, Got in zip(Cases, RunAll(Tool, [Case.encode('utf-8') for Case in Cases])):
            Problem = Check(Case.encode('utf-8'), Got)
            if not Problem and isinstance(Got, str) != (Name != 'good'): Problem = f'expected {Name}, got {Got}'
            if Problem: Failed += 1; print(f'FAIL {Name} {Case!r}: {Problem}')
        print(f'{len(Cases)} {Name} files checked')
    Seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    Count = int(sys.argv[1]) if len(sys.argv) > 1 else 20000
    Random, Mutated = random.Random(Seed), []
    Pieces = ['\n', '=', '.', ',', '[', ']', '"', "'", '#', ' ', '0', '1', '_', '-', '+', 'e', 'x', 'a', 'b', '\\', 'true', '1.5', '\r\n', '[a]\n', 'a = 1\n', '\t', '\\u0041', '9']
    for _ in range(Count):
        Text = '\n'.join(Random.sample(Good, Random.randint(1, 2)))
        for _ in range(Random.randint(0, 4)):
            At = Random.randint(0, len(Text)); Cut = At + Random.choice([0, 0, 1, 2, 5])
            Text = Text[:At] + Random.choice(Pieces) * Random.randint(0, 1) + Text[Cut:]
        Mutated.append(Text.encode('utf-8'))
    for Data, Got in zip(Mutated, RunAll(Tool, Mutated)):
        Problem = Check(Data, Got)
        Tally['rejected' if isinstance(Got, str) else 'accepted'] += 1
        if Problem: Failed += 1; print(f'FAIL mutated {Data!r}: {Problem}')
    print(f'{Count} mutated files compared with tomllib: {Tally}')
    print('all passed' if not Failed else f'{Failed} failed')
    return bool(Failed)

if __name__ == '__main__': sys.exit(Main())
