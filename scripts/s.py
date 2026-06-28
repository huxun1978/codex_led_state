import sys
p = r"C:\Users\huawei\Documents\Ledlight\status.txt"
s = sys.argv[1] if len(sys.argv) > 1 else "IDLE"
with open(p, "w", encoding="utf-8") as f:
    f.write(s)
