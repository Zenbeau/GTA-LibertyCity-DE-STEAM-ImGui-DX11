.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN JumpBack9 : QWORD
EXTERN HiddenPackage_Coords : QWORD
EXTERN Rampage_Coords : QWORD
EXTERN moduleAddressA : QWORD
EXTERN moduleAddressB : QWORD

PickupCoords PROC
newmemH:
	cmp dword ptr [rbx+078h],1321
	je HiddenPackage
	cmp dword ptr [rbx+078h],1392
	je Rampage
	jmp codeH
	
HiddenPackage:
	push rcx
	lea rcx,[rbx+03Ch]
	mov [HiddenPackage_Coords],rcx
	pop rcx
	jmp codeH

Rampage:
	push rcx
	lea rcx,[rbx+03Ch]
	mov [Rampage_Coords],rcx
	pop rcx
	jmp codeH

codeH:
	movss xmm2,dword ptr [rbx+03Ch]
  
	push rax
	mov rax,moduleAddressA
	subss xmm2,dword ptr [rax]
	pop rax
  
	push rax
	mov rax,moduleAddressB
	subss xmm1,dword ptr [rax]
	pop rax

    jmp [JumpBack9]

PickupCoords ENDP
END