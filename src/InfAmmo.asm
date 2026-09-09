.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN ammo_Flag : BYTE
EXTERN JumpBack2 : QWORD
EXTERN conditionaljumpA : QWORD

InfiniteAmmo PROC
newmemE:
	cmp byte ptr [ammo_Flag], 0
	je codeE
	push rsi
    mov rsi,[moduleBase]
    cmp rbx,[rsi + 4D9FC88h]
    pop rsi
    jne codeE
    mov dword ptr [rdi+0Ch],9931
    mov dword ptr [rdi+08],31
    
codeE:
	cmp dword ptr [rdi+08],00
    jng conditionA
    lea eax,[r14-02]
    jmp [JumpBack2]
    
conditionA:
    jmp [conditionaljumpA]

InfiniteAmmo ENDP
END