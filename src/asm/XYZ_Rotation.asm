.data

.code
ALIGN 16

EXTERN moduleBase : QWORD
EXTERN vFly_Flag : BYTE
EXTERN controllerVehicleFlyActive : BYTE
EXTERN JumpBack7 : QWORD

VehicleFlyRotation PROC
newmemH:
	cmp byte ptr [vFly_Flag], 0
	je codeH
	cmp byte ptr [controllerVehicleFlyActive], 0
	je codeH
	push rsi
	mov rsi, [moduleBase]
	mov rsi, [rsi + 4D9FC88h]
	test rsi, rsi
	je notOccupied
	cmp byte ptr [rsi+4A0h], 0
	je notOccupied
	cmp rcx, [rsi+498h]
	pop rsi
	jne codeH
	mov dword ptr [rcx+120h], 0
	mov dword ptr [rcx+124h], 0
	mov dword ptr [rcx+128h], 0
	ret
notOccupied:
	pop rsi

codeH:
    sub rsp,28h
    movss xmm3,dword ptr [rcx+08h]
    push rax
    mov rax,[moduleBase]
    movss xmm5,dword ptr [rax + 503A5BCh]
    pop rax
    jmp [JumpBack7]

VehicleFlyRotation ENDP
END