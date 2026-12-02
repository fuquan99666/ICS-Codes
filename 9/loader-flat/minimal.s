# 0 "minimal.S"
# 0 "<built-in>"
# 0 "<command-line>"
# 1 "/usr/include/stdc-predef.h" 1 3
# 0 "<command-line>" 2
# 1 "minimal.S"
# 1 "/usr/include/sys/syscall.h" 1 3
# 24 "/usr/include/sys/syscall.h" 3
# 1 "/usr/include/asm/unistd.h" 1 3
# 20 "/usr/include/asm/unistd.h" 3
# 1 "/usr/include/asm/unistd_64.h" 1 3
# 21 "/usr/include/asm/unistd.h" 2 3
# 25 "/usr/include/sys/syscall.h" 2 3




# 1 "/usr/include/bits/syscall.h" 1 3
# 30 "/usr/include/sys/syscall.h" 2 3
# 2 "minimal.S" 2

.globl _start
_start:
  movq $1, %rax
  movq $1, %rdi
  lea st(%rip), %rsi
  movq $(ed - st), %rdx
  syscall

  movq $60, %rax
  movq $1, %rdi
  syscall

st:
  .ascii "\033[01;31mHello, OS World\033[0m\n"
ed:
