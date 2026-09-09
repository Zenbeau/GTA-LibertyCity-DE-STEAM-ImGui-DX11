.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN rotation_Flag : BYTE
EXTERN JumpBack7 : QWORD

FreezeRotation PROC
newmemH:
    cmp byte ptr [rotation_Flag], 0
	je codeH
	push rsi
	mov rsi, [moduleBase]
	cmp rcx, [rsi + 516DF08h]
	pop rsi
	jne codeH
	ret

codeH:
    sub rsp,28h
    movss xmm3,dword ptr [rcx+08h]
    push rax
    mov rax,[moduleBase]
    movss xmm5,dword ptr [rax + 503A5BCh]
    pop rax
    jmp [JumpBack7]

FreezeRotation ENDP
END