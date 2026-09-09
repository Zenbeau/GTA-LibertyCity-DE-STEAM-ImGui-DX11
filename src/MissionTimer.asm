.data

.code
ALIGN 16

EXTERN timer1_Flag : BYTE
EXTERN JumpBack5 : QWORD

MissionTimer PROC
newmemG:
	cmp byte ptr [timer1_Flag], 0
	je codeG
	cvttss2si rax,xmm0
	sub r8d,eax
    ;mov [r9+r12+04FD0470h],r8d
    jmp [JumpBack5]

codeG:
    cvttss2si rax,xmm0
	sub r8d,eax
    mov [r9+r12+04FD0470h],r8d
    jmp [JumpBack5]

MissionTimer ENDP
END