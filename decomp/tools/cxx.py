"""What clang knows about a unit: class layouts, signatures, virtual tables, enum values, global variables."""
import functools
import json
import re
import subprocess

from shapes import SHAPES, template

# How clang compiles the sources: for check.py, and for the port
FLAGS = ('--target=powerpc-none-eabi -mcpu=750 -ffreestanding -fsigned-char -fshort-wchar -fno-math-errno '
         '-mllvm -opt-disable=deadargelim,ipsccp,function-attrs,sccp,correlated-propagation -fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv -finline-hint-functions -ffunction-sections -fkeep-persistent-storage-variables -fno-stack-protector -Wall').split()
FLAGS_C = '-std=gnu11 -DTEST_BUILD -D__abs=__builtin_abs -D__fabs=__builtin_fabs -fno-builtin -Wno-parentheses -Werror=implicit-function-declaration'.split()       # `while (c = *s++)`
FLAGS_CPP = '-std=c++17 -nostdinc++ -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wno-unused-private-field'.split()

SCALARS = {
    'bool': 1, '_Bool': 1, 'char': 1, 'signed char': 1, 'unsigned char': 1, 'uchar': 1, 'char8_t': 1,
    'short': 2, 'unsigned short': 2, 'ushort': 2, 'char16_t': 2, 'int': 4, 'unsigned int': 4, 'uint': 4,
    'wchar_t': 2, 'char32_t': 4, 'long': 4, 'unsigned long': 4, 'ulong': 4, 'long long': 8, 'unsigned long long': 8,
    'size_t': 4, 'float': 4, 'double': 8,
}


@functools.lru_cache(None)
def strip_cv(t):
    t = re.sub(r'\b(const|volatile|struct|class|union|enum|__restrict|restrict)\b', ' ', t)
    t = re.sub(r'\s+', ' ', t).strip()
    return re.sub(r'\s*([*&>,])', r'\1', re.sub(r'<\s+', '<', t))


def split_args(t):
    """A template's arguments."""
    out, depth = [''], 0
    for ch in t[t.find('<') + 1:t.rfind('>')] if '<' in t else '':
        depth += (ch in '<(') - (ch in '>)')
        if ch == ',' and depth == 0:
            out.append('')
        else:
            out[-1] += ch
    return [x.strip() for x in out if x.strip()]


def kept(fn):
    """Remember a question's answer: the runs ask the same few millions of times."""
    @functools.wraps(fn)
    def ask(self, *args):
        key = (fn, *args)
        if key not in self.memo:
            self.memo[key] = fn(self, *args)
        return self.memo[key]
    return ask


class Cxx:
    def __init__(self, clang, flags, src):
        base = [clang, *flags, '-DMGS_AST', '-fsyntax-only', '-w', '-ferror-limit=0', '-Xclang']
        a = subprocess.Popen([*base, '-ast-dump=json', '-Xclang', '-skip-function-bodies', src],
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        b = subprocess.Popen([*base, '-fdump-record-layouts-complete', src],
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        self.records, self.sizes, self.memo, self.inside, self.members = {}, {}, {}, {}, {}
        self._layouts(b.stdout.read().decode('utf-8', 'replace'))
        self.fns, self.enums, self.vars, self.classes, self.typedefs, self.var_names = {}, {}, {}, {}, {}, {}
        self._walk(json.loads(a.stdout.read()), '')
        a.wait()
        b.wait()
        self._names = {}
        for n in list(self.sizes) + list(self.enums):
            self._names.setdefault(n.split('::')[-1] if '<' not in n else n, []).append(n)

    # -- layouts
    def _layouts(self, text):
        for block in text.split('*** Dumping AST Record Layout')[1:]:
            lines = block.strip('\n').splitlines()
            head = re.match(r'\s*0 \| (?:class|struct|union) (.*?)(?: \(empty\))?$', lines[0])
            if not head:
                continue
            name, leaves, stack, inside, named = strip_cv(head[1]), [], [], [], []
            for ln in lines[1:]:
                m = re.match(r'\s*(\d+)(?::(\d+)-(\d+))? \| (\s*)(.*)$', ln)
                if not m:
                    z = re.search(r'\[sizeof=(\d+)', ln)
                    if z:
                        self.sizes[name] = int(z[1])
                    continue
                off, depth, body = int(m[1]), len(m[4]), m[5]
                while stack and stack[-1][0] >= depth:
                    stack.pop()
                owner = stack[-1][1] if stack else name
                bits = (int(m[2]), int(m[3])) if m[2] is not None else None
                if body.endswith('vtable pointer)'):
                    leaves.append([off, 'vptr', body[1:].rsplit(' vtable', 1)[0], None, '', owner])
                    continue
                aggregate = re.match(r'(?:class|struct|union) ', body)
                body = re.sub(r' \((primary )?(virtual )?base\)( \(empty\))?$| \(empty\)$', '', body)
                typ, _, field = body.rpartition(' ')
                if typ.endswith(('*', ']', ')')):       # in C `struct X * mNext` begins like a struct held directly
                    aggregate = 'unnamed' in typ and not typ.endswith(('*', ']'))
                if aggregate:
                    if not stack:       # held directly: a base or a member, kept to find containers by
                        inside.append([off, strip_cv(body if m[5].endswith(('base)', 'base) (empty)')) else typ), field])
                        named.append([off, 'field', '', None, field, owner])
                    stack.append((depth, strip_cv(body if m[5].endswith(('base)', 'base) (empty)')) else typ)))
                    continue
                leaves.append([off, 'field', typ, bits, field, owner])
            self.records[name] = leaves
            self.inside[name] = inside
            self.members[name] = {x[4]: x[0] for x in reversed(leaves + named) if x[4]}

    # -- declarations
    def _walk(self, n, scope):
        k = n.get('kind')
        name = n.get('name', '')
        inner = scope
        if k == 'ClassTemplateSpecializationDecl':
            name = strip_cv(f"{name}<{', '.join(self._args(n))}>")
        if k in ('RecordDecl', 'CXXRecordDecl', 'ClassTemplateSpecializationDecl', 'NamespaceDecl'):
            inner = f'{scope}::{name}' if scope and name else (scope or name)
            if k == 'RecordDecl':
                inner = scope           # in C a struct inside another isn't part of its name
                if name and n.get('completeDefinition'):
                    self.classes[name] = dict(trivial=True, bases=[], virtuals=[])
            elif k != 'NamespaceDecl' and n.get('completeDefinition'):
                d = n.get('definitionData', {})
                self.classes[inner] = dict(
                    trivial=d.get('isTriviallyCopyable', False),
                    bases=[b['type'].get('desugaredQualType', b['type']['qualType']) for b in n.get('bases', [])],
                    virtuals=[self._method(c) for c in n.get('inner', [])
                              if c.get('kind') in ('CXXMethodDecl', 'CXXDestructorDecl')])
        elif k == 'EnumDecl':
            vals, last = [], -1
            for c in n.get('inner', []):
                if c.get('kind') == 'EnumConstantDecl':
                    x, v = c, None
                    while v is None and x.get('inner'):      # the value may sit below casts
                        x = x['inner'][-1]
                        v = x.get('value')
                    last = int(v) if v is not None else last + 1
                    vals.append(last)
            if name:
                full = f'{scope}::{name}' if scope else name
                if vals or full not in self.enums:
                    self.enums[full] = (vals, SCALARS.get(n.get('fixedUnderlyingType', {}).get('qualType', 'int'), 4))
        elif k in ('TypedefDecl', 'TypeAliasDecl') and name:
            self.typedefs[f'{scope}::{name}' if scope else name] = n['type'].get('desugaredQualType', n['type']['qualType'])
        elif k == 'VarDecl' and 'mangledName' in n:
            self.vars[n['mangledName']] = n['type'].get('desugaredQualType', n['type']['qualType'])
            self.var_names[n['mangledName']] = f'{scope}::{name}' if scope else name
        elif k in ('FunctionDecl', 'CXXMethodDecl', 'CXXConstructorDecl', 'CXXDestructorDecl', 'CXXConversionDecl') \
                and 'mangledName' in n:
            f = self._method(n)
            prev = self.fns.get(n['mangledName'])
            f['cls'] = prev['cls'] if prev and prev['cls'] else scope if k != 'FunctionDecl' else ''
            f['qual'] = f'{scope}::{name}' if scope else name
            f['static'] = f['static'] or bool(prev and prev['static'])
            self.fns[n['mangledName']] = f
            return
        for c in n.get('inner', []):
            if isinstance(c, dict):
                self._walk(c, inner)

    def _args(self, n):
        out = []
        for c in n.get('inner', []):
            if c.get('kind') == 'TemplateArgument':
                if 'type' in c:
                    out.append(c['type'].get('desugaredQualType', c['type']['qualType']))
                elif 'value' in c:
                    out.append(str(c['value']))
                else:
                    out += self._args(c)
        return out

    @staticmethod
    def _method(n):
        t = n['type']
        q = t.get('desugaredQualType', t['qualType'])
        depth, cut = 0, len(q)       # the return type ends at the parameter list's bracket
        for i, ch in enumerate(q):
            if ch == '<':
                depth += 1
            elif ch == '>':
                depth -= 1
            elif ch == '(' and depth == 0:
                cut = i
                break
        return dict(name=n.get('name', ''), kind=n['kind'], ret=q[:cut].strip(), type=q[cut:],
                    params=[c['type'].get('desugaredQualType', c['type']['qualType'])
                            for c in n.get('inner', []) if c.get('kind') == 'ParmVarDecl'],
                    virtual=n.get('virtual', False), static=n.get('storageClass') == 'static',
                    ctor=n['kind'] in ('CXXConstructorDecl', 'CXXDestructorDecl'), cls='')

    # -- questions
    @kept
    def resolve(self, t, scope=''):
        """A type's full name as the layouts and enums spell it, or the bare name when unknown."""
        t = strip_cv(t)
        for _ in range(4):
            if t in self.sizes or t in SCALARS:
                break
            parts = scope.split('::') if scope else []
            for i in range(len(parts), -1, -1):
                full = '::'.join(parts[:i] + [t])
                if full in self.typedefs:
                    t = strip_cv(self.typedefs[full])
                    break
            else:
                break
        if t in self.sizes or t in self.enums or t in SCALARS or t.endswith(('*', '&')):
            return t
        parts = scope.split('::')
        for i in range(len(parts), 0, -1):
            full = '::'.join(parts[:i]) + '::' + t
            if full in self.sizes or full in self.enums:
                return full
        hits = [x for x in self._names.get(t.split('::')[-1], []) if x == t or x.endswith('::' + t)]
        return hits[0] if len(hits) == 1 else t

    @kept
    def size(self, t, scope=''):
        t = self.resolve(t, scope)
        m = re.match(r'(.*?)\[(\d+)\](.*)$', t)
        if m:
            return int(m[2]) * (self.size(m[1] + m[3], scope) or 0)
        if '(' in t and t.endswith(')'):
            return 12 if '::*' in t else 4
        if t.endswith(('*', '&')):
            return 4
        return SCALARS.get(t) or self.sizes.get(t) or (self.enums[t][1] if t in self.enums else None)

    @kept
    def shaped(self, t, scope='', at=0):
        """The containers in a type that have a builder: [offset, class], outermost only."""
        t = self.resolve(t, scope)
        m = re.match(r'(.*?)\[(\d+)\](.*)$', t)
        if m:
            one = self.size(m[1] + m[3], scope) or 0
            each = self.shaped(m[1] + m[3], scope)
            return [[at + i * one + off, c] for i in range(int(m[2])) for off, c in each]
        if (template(t) in SHAPES or template(t) in self.memo.get('shapes', ())) and t in self.records:
            return [[at, t]]
        out = [x for off, typ, _ in self.inside.get(t, []) for x in self.shaped(typ, t, at + off)]
        for off, kind, typ, bits, _, _ in self.records.get(t, []):
            if '[' in typ:
                out += self.shaped(typ, t, at + off)
        return out

    @kept
    def flat(self, t, scope='', at=0):
        """Every scalar in a type: [offset, type, bits, field, owner]."""
        t = self.resolve(t, scope)
        m = re.match(r'(.*?)\[(\d+)\](.*)$', t)
        if m:
            one = self.size(m[1] + m[3], scope) or 0
            if strip_cv(m[1]) in ('char', 'unsigned char', 'uchar'):
                return [[at, t, None, '', scope]]
            return [x for i in range(int(m[2])) for x in self.flat(m[1] + m[3], scope, at + i * one)]
        if t not in self.records:
            return [[at, t, None, '', scope]]
        out = []
        for off, kind, typ, bits, field, own in self.records[t]:
            if kind == 'vptr':
                out.append([at + off, 'vptr', None, typ, own])
            elif bits:
                out.append([at + off, typ, bits, field, own])
            else:
                for x in self.flat(typ, own, at + off):
                    out.append([x[0], x[1], x[2], x[3] or field, x[4]])
        return out

    @kept
    def pointee_sig(self, t):
        """The signature behind a function pointer or member function pointer type."""
        m = re.match(r'(.*?)\((?:(.*)::)?\*\)\((.*)\)( const)?', re.sub(r'\s+', ' ', t))
        if not m:
            return None
        params, depth = [''], 0
        for ch in m[3]:
            depth += (ch in '<(') - (ch in '>)')
            if ch == ',' and depth == 0:
                params.append('')
            else:
                params[-1] += ch
        params = [p.strip() for p in params if p.strip() not in ('', 'void', '...')]
        return dict(name='', kind='pointer', ret=m[1].strip(), type='()' + (m[4] or ''), params=params, virtual=False,
                    static=not m[2], ctor=False, cls=m[2] or '')

    @kept
    def vtable(self, cls):
        """The functions behind a class's table, in order; a destructor takes two places."""
        c = self.classes.get(cls)
        if not c:
            return []
        slots = []
        for b in c['bases']:
            slots = [dict(s) for s in self.vtable(self.resolve(b, cls))]
            break
        for m in c['virtuals']:
            dtor = m['kind'] == 'CXXDestructorDecl'
            hit = [i for i, s in enumerate(slots) if (s['kind'] == 'CXXDestructorDecl') == dtor and
                   (dtor or s['name'] == m['name'] and s['type'].split(' noexcept')[0] == m['type'].split(' noexcept')[0])]
            if hit:
                for i in hit:
                    slots[i] = dict(m, cls=cls)
            elif m['virtual']:
                slots += [dict(m, cls=cls)] * (2 if dtor else 1)
        return slots
