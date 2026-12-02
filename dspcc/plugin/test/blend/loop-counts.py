import re
import sys

kernels = re.findall(r"^(\w+):[^\n]*\n(.*?)^\.Lfunc_end", sys.stdin.read(), re.M | re.S)
for kernel, body in kernels:
    loop = re.search(
        r"^(\.LBB\d+_\d+):[^\n]*Inner Loop Header[^\n]*\n(.*?^\t(?:jne|b\.ne)\t\1$)",
        body, re.M | re.S,
    )[2]
    opcodes = re.findall(r"^\t([a-z][\w.]*)\b", loop, re.M)
    step = re.search(r"^\t(?:addq\t\$(\d+),|subs\tx\d+, x\d+, #(\d+))", loop, re.M)
    print(f"{kernel} {len(opcodes)}/{step[1] or step[2]}", *opcodes)
