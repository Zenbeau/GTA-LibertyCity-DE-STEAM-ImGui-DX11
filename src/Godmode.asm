.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN godmode_Flag : BYTE
EXTERN JumpBack0 : QWORD

Godmode PROC
newmemA:
	cmp byte ptr [godmode_Flag], 0
	je codeA
	push rsi
	mov rsi, [moduleBase]
	cmp rcx, [rsi + 4D9FC88h]
	pop rsi
	jne codeA
	ret

codeA:
	mov [rsp+018h],rbx
	push rbp
	push rsi
	push rdi
	push r12
	push r13
	push r14
    jmp [JumpBack0]

Godmode ENDP
END