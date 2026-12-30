"""Compares src/core/secret.cpp with the Python library "cryptography".   pip install cryptography; python test/secret_test.py"""
import ctypes, os, subprocess, tempfile, hashlib
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey, X25519PublicKey
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.cmac import CMAC
from cryptography.hazmat.primitives import serialization as S
here = os.path.dirname(os.path.abspath(__file__)); d = tempfile.mkdtemp()
open(d + '/w.cpp', 'w').write('#include "%s/../hail915/src/core/secret.cpp"\nextern "C" { void sha(const uint8_t*p,size_t n,uint8_t*o){secret::Sha().add(p,n).end(o);} void mac(const uint8_t*k,const uint8_t*h,const uint8_t*p,size_t n,uint8_t*o){secret::cmac(k,h,p,n,o);} void str(const uint8_t*k,const uint8_t*s,uint8_t*p,size_t n){secret::stream(k,s,p,n);} void x(uint8_t*o,const uint8_t*s,const uint8_t*p){secret::x25519(o,s,p);} void pub(uint8_t*o,const uint8_t*s){secret::publicKey(o,s);} }' % here)
subprocess.run(['g++', '-O2', '-fsanitize=undefined', '-fno-sanitize-recover', '-static-libubsan', '-shared', '-fPIC', '-o', d + '/w.so', d + '/w.cpp'], check=True); L = ctypes.CDLL(d + '/w.so'); Z = ctypes.c_size_t
def call(f, size, *a): o = ctypes.create_string_buffer(size); return f, o, a
for i in range(400):
    n = i if i < 200 else os.urandom(1)[0]; p = os.urandom(n); k = os.urandom(32); h = os.urandom(16)
    o = ctypes.create_string_buffer(32); L.sha(p, Z(n), o); assert o.raw == hashlib.sha256(p).digest()
    o = ctypes.create_string_buffer(16); L.mac(k, h, p, Z(n), o); c = CMAC(algorithms.AES(k)); c.update(h + p); assert o.raw == c.finalize(), n
    s = os.urandom(12); b = ctypes.create_string_buffer(p, max(n, 1)); L.str(k, s, b, Z(n)); e = Cipher(algorithms.AES(k), modes.CTR(s + bytes(4))).encryptor(); assert b.raw[:n] == e.update(p) + e.finalize()
raw = lambda q: q.public_bytes(S.Encoding.Raw, S.PublicFormat.Raw)
for i in range(300):
    a, b = os.urandom(32), os.urandom(32); A, B = X25519PrivateKey.from_private_bytes(a), X25519PrivateKey.from_private_bytes(b)
    o = ctypes.create_string_buffer(32); L.pub(o, a); assert o.raw == raw(A.public_key()); L.x(o, a, raw(B.public_key())); assert o.raw == A.exchange(B.public_key())
u = (9).to_bytes(32, 'little'); k = u
for i in range(1000): o = ctypes.create_string_buffer(32); L.x(o, k, u); u, k = k, o.raw
assert k.hex() == '684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51', 'RFC 7748, 1000 rounds'
print('all passed')
