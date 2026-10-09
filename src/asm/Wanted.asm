.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN wanted_Flag : BYTE
EXTERN JumpBack3 : QWORD

wanted1 PROC
newmemF:
	;pushf
    cmp byte ptr [wanted_Flag], 0
	je codeF
    ;popf
    cmp dword ptr [rcx+018h],0
    jne codeF
    ret
    
codeF:
    ;popf
    mov eax,[rcx]
    push rsi
	mov rsi, [moduleBase]
	mov edx, [rsi + 4D679C8h]
	pop rsi
    mov r8d,[rcx+18h]
    cmp eax,edx
    jmp [JumpBack3]

wanted1 ENDP
END