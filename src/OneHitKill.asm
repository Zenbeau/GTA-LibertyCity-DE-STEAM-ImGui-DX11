.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN ohk_Flag : BYTE
EXTERN JumpBack1 : QWORD
EXTERN dmgVal : DWORD

OneHitKill PROC
newmemB:
	cmp [ohk_Flag],0
	je codeB
	push rbx
	mov rbx,[moduleBase]
	cmp rcx,[rbx + 4D9FC88h]  ; check victim for player
	je point_A				  ; if victim = player, jump to original code
	cmp rdx,[rbx + 4D9FC88h]  ; check damager for player
	pop rbx
	jne codeB				  ;  if damager != player, jump to original code
	
	movss xmm3,[dmgVal]		  ; apply Super Damage

	push r15
	sub rsp,00000080h
	push rbx
	mov rbx, moduleBase
	lea rax, [rbx + 4FC306Fh]
	pop rbx
	movzx eax,byte ptr [rax]
	jmp [JumpBack1]

point_A:
	pop rbx

codeB:
	push r15
	sub rsp,00000080h
	push rbx
	mov rbx, moduleBase
	lea rax, [rbx + 4FC306Fh]
	pop rbx
	movzx eax,byte ptr [rax]
	jmp [JumpBack1]

OneHitKill ENDP
END