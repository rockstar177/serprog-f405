#!/usr/bin/env python3
# ---------------------------------------------------------------------------
# bq8055a (TI bq8030/8050/8055 family) SHA-1 unseal PROBER over serprog-f405.
#
# The crypto runs on the PC; the F405 is only a dumb SMBus pipe (your custom
# serprog commands 0x81/0x82/0x83/0x87).
#
# WHY A PROBER (not a one-shot):
#   The exact authenticate choreography for this gauge is NOT public (the
#   SmartBatteryHack wiki marks it TODO). But the previous live run told us a
#   lot, so instead of guessing we let the chip answer:
#     * step order fixed: command (0x0031/0x0032) -> 0x00 FIRST, then challenge
#       (your old script sent the challenge first, so the engine was never armed)
#     * 0x2F returned ASCII, not a hash -> sweep the response register
#     * the 0xf8 "NACK mid-block" was likely the fixed-32 block write hitting a
#       register that wants a 20-byte block -> also try presenting the 20-byte
#       challenge as 10 word-writes (uses your proven write_word, no FW change)
#   TI double-SHA1 is confirmed correct: resp = SHA1( key || SHA1(key||M) ).
#
# HONEST CAVEAT: even a perfect choreography still needs the *right* key.
# Lenovo almost certainly changed it from the datasheet default. This prober
# tells us one thing clearly: is the SHA-1 engine reachable at all, and is the
# default key the one (it won't be). "Engine answers, key wrong" is the likely
# verdict -> then it's a dead end without the OEM key.
#
#   sudo pacman -S python-pyserial
#   python3 bq_unseal.py
# ---------------------------------------------------------------------------
import serial, hashlib, os

DEV  = "/dev/ttyACM0"
ADDR = 0x16                      # 8-bit SMBus address of the gauge

S_ACK = 0x06
C_RDW, C_RDBLK, C_WRW, C_UNSEAL, C_WRBLK = 0x81, 0x82, 0x83, 0x86, 0x87

DEFAULT_KEY = bytes.fromhex("CBA4CBA4CBA4CBA4C317C317C317C317")

REG_MFR_ACCESS = 0x00            # ManufacturerAccess: 0x0031 Unseal, 0x0032 Full Access
REG_MFR_INPUT  = 0x2F            # ManufacturerInput: challenge I/O (candidate)
CMD_UNSEAL     = 0x0031
CMD_FULLACCESS = 0x0032

RESP_REGS = [0x2F, 0x37, 0x44, 0x23]   # where the 20-byte HMAC might come back

ser = serial.Serial(DEV, 115200, timeout=0.6)   # CDC ignores the baud value

# ---- serprog client (unchanged, proven against the live pack) ----
def _rd(n): return ser.read(n)

def read_word(reg):
    ser.write(bytes([C_RDW, ADDR, reg])); r = _rd(4)          # 06 st lo hi
    if len(r) < 4 or r[0] != S_ACK: return 0xFF, 0
    return r[1], r[2] | (r[3] << 8)

def read_block(reg, maxlen=32):
    ser.write(bytes([C_RDBLK, ADDR, reg])); r = _rd(3 + maxlen)  # 06 st n data..
    if len(r) < 3 or r[0] != S_ACK: return 0xFF, b""
    return r[1], bytes(r[3:3 + r[2]])

def write_word(reg, val):
    ser.write(bytes([C_WRW, ADDR, reg, val & 0xff, (val >> 8) & 0xff]))
    r = _rd(2); return r[1] if len(r) >= 2 else 0xFF

def write_block32(reg, data, pec=0):
    buf = bytes(data[:32]) + bytes(32 - len(data[:32]))        # pad to fixed 32
    ser.write(bytes([C_WRBLK, reg]) + buf + bytes([pec & 1]))  # last byte = with_pec flag
    r = _rd(2); return r[1] if len(r) >= 2 else 0xFF

# ---- TI double-SHA1 digest ----
def ti_digest(key16, msg20):
    inner = hashlib.sha1(key16 + msg20).digest()
    return hashlib.sha1(key16 + inner).digest()

def is_sealed():
    """A control write to 0x00 is refused while sealed (we saw 0xF7/non-zero)."""
    return write_word(REG_MFR_ACCESS, 0x0001) != 0x00

# ---- helpers: present the 20-byte challenge two ways ----
def present_block(reg, M, wp):
    return write_block32(reg, M, pec=wp)

def present_words(reg, M):
    st = 0x00
    for i in range(0, 20, 2):
        st = write_word(reg, M[i] | (M[i + 1] << 8))
    return st                                    # status of the last word

# ---- helpers: read the 20-byte response two ways ----
def read_resp_block(reg):
    return read_block(reg, 20)

def read_resp_words(reg):
    out = bytearray(); st = 0x00
    for _ in range(10):
        st, v = read_word(reg)
        out += bytes([v & 0xff, (v >> 8) & 0xff])
    return st, bytes(out)

# ---- classify a 20-byte blob: real hash vs ASCII/filler ----
def looks_like_hash(b):
    if len(b) < 16:            return False       # too short
    if len(set(b)) < 8:        return False       # filler / low entropy (00s, 32s)
    if all(32 <= x < 127 for x in b): return False  # pure printable ASCII string
    return True

# ---- try to match a device response against the default key, all byte orders ----
def try_match(M, resp, key=DEFAULT_KEY):
    for kr in (False, True):                       # key reversed?
        for mr in (False, True):                   # message reversed in the digest?
            for rr in (False, True):               # response byte-reversed on wire?
                host = ti_digest(key[::-1] if kr else key,
                                 M[::-1] if mr else M)
                dev  = resp[::-1] if rr else resp
                if host == dev:
                    return (kr, mr, rr)
    return None

# ---- the sweep ----
def probe():
    print("sealed at start:", is_sealed())
    M = os.urandom(20)
    print("challenge M :", M.hex())
    hit_hash = False
    hit_match = None

    for pres in ("words", "block"):                # present challenge method
        for cmd in (CMD_UNSEAL, CMD_FULLACCESS):
            # 1) arm the engine  (NACK on 0x00 while sealed is expected, proceed anyway)
            st_cmd = write_word(REG_MFR_ACCESS, cmd)
            # 2) present the challenge to 0x2F
            if pres == "block":
                st_ch = present_block(REG_MFR_INPUT, M, wp=1)   # with_pec=1
            else:
                st_ch = present_words(REG_MFR_INPUT, M)

            tag = f"[pres={pres:5s} cmd={cmd:#06x} arm_st={st_cmd:#04x} ch_st={st_ch:#04x}]"

            # 3) read the response from each candidate register, both ways
            for rreg in RESP_REGS:
                for rmeth, rfn in (("blk", read_resp_block), ("wrd", read_resp_words)):
                    st, resp = rfn(rreg)
                    if st != 0x00 or not resp:
                        continue
                    klass = "HASH?" if looks_like_hash(resp) else "ascii/filler"
                    if klass == "HASH?":
                        hit_hash = True
                        print(f"{tag} resp<-{rreg:#04x}/{rmeth} st={st:#04x} "
                              f"{klass} {resp.hex()}")
                        m = try_match(M, resp)
                        if m:
                            hit_match = (tag, rreg, rmeth, m)
                            kr, mr, rr = m
                            print(f"    *** MATCH *** default key, "
                                  f"KEY_REV={kr} MSG_REV={mr} RESP_REV={rr}")

    print("\n--- verdict ---")
    if hit_match:
        print("The default key verifies -> the gauge accepts it. Choreography:", hit_match)
    elif hit_hash:
        print("Engine IS reachable (got real-looking 20-byte digests), but the")
        print("default key does NOT match -> blocked on the OEM (Lenovo) key.")
    else:
        print("No hash-like response from any register/method. Either SHA-1 unseal")
        print("isn't exposed over SMBus on this chip (unseal may be a 2-word key),")
        print("or the challenge isn't landing (needs a variable-length block write).")
    print("sealed now?", is_sealed())

if __name__ == "__main__":
    probe()
