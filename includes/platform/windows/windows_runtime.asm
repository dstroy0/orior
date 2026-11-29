; orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
; SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
;
; The calls that MSVC emits and that no source of C can give under /GL: the probe of the stack, and the four calls of
; memory for the copies and the fills of structures. Each keeps RSI and RDI, which the convention of the calls of x64
; keeps, through R9, R10 and R11, and leaves the flag of the direction clear.
_TEXT SEGMENT

; The probe of the stack before a frame of more than one page, with the bytes of the frame in RAX. It touches each page
; from the limit of the stack down to the bottom of the frame, and so the guard page of the stack moves down one page
; at a time. It keeps every register but R10 and R11, which it puts back too.
PUBLIC __chkstk
__chkstk PROC
    sub     rsp, 16
    mov     [rsp], r10
    mov     [rsp + 8], r11
    ; the bottom of the frame: the stack of the caller less the frame, or 0 where the frame passes the stack
    xor     r11, r11
    lea     r10, [rsp + 24]
    sub     r10, rax
    cmovb   r10, r11
    ; the limit of the stack of the thread, from its block of the system
    mov     r11, qword ptr gs:[16]
    cmp     r10, r11
    jae     chkstk_done
    and     r10w, 0F000h
chkstk_probe:
    lea     r11, [r11 - 4096]
    mov     byte ptr [r11], 0
    cmp     r10, r11
    jne     chkstk_probe
chkstk_done:
    mov     r10, [rsp]
    mov     r11, [rsp + 8]
    add     rsp, 16
    ret
__chkstk ENDP

; The bytes from RCX filled with the low byte of EDX, R8 of them. The answer is RCX.
PUBLIC memset
memset PROC
    mov     r9, rdi
    mov     r11, rcx
    mov     rdi, rcx
    mov     eax, edx
    mov     rcx, r8
    rep     stosb
    mov     rdi, r9
    mov     rax, r11
    ret
memset ENDP

; R8 bytes from RDX copied to RCX, upward. The answer is RCX.
PUBLIC memcpy
memcpy PROC
    mov     r9, rdi
    mov     r10, rsi
    mov     rax, rcx
    mov     rdi, rcx
    mov     rsi, rdx
    mov     rcx, r8
    rep     movsb
    mov     rdi, r9
    mov     rsi, r10
    ret
memcpy ENDP

; R8 bytes from RDX copied to RCX, where the two may overlap. A destination inside the source takes the copy downward,
; from the last byte, and any other takes it upward. The answer is RCX.
PUBLIC memmove
memmove PROC
    mov     r9, rdi
    mov     r10, rsi
    mov     rax, rcx
    mov     rdi, rcx
    mov     rsi, rdx
    mov     rcx, r8
    cmp     rdi, rsi
    jbe     memmove_up
    lea     r11, [rsi + r8]
    cmp     rdi, r11
    jae     memmove_up
    lea     rsi, [rsi + r8 - 1]
    lea     rdi, [rdi + r8 - 1]
    std
    rep     movsb
    cld
    jmp     memmove_done
memmove_up:
    rep     movsb
memmove_done:
    mov     rdi, r9
    mov     rsi, r10
    ret
memmove ENDP

; R8 bytes from RCX and from RDX compared, to the first that differs. The answer is 0 where they are the same, and
; otherwise the difference of the first two bytes that differ, each read as unsigned.
PUBLIC memcmp
memcmp PROC
    mov     r9, rdi
    mov     r10, rsi
    mov     rsi, rcx
    mov     rdi, rdx
    mov     rcx, r8
    xor     eax, eax
    test    rcx, rcx
    jz      memcmp_done
    repe    cmpsb
    je      memcmp_done
    movzx   eax, byte ptr [rsi - 1]
    movzx   edx, byte ptr [rdi - 1]
    sub     eax, edx
memcmp_done:
    mov     rdi, r9
    mov     rsi, r10
    ret
memcmp ENDP

_TEXT ENDS
END
