.data

.code
ALIGN 16

EXTERN JumpBack8 : QWORD
EXTERN OrderStuff : PROC

MainThread3 PROC
newmemI:
	push rax
    push rbx
    push rcx
    push rdx
    push rdi
    push rsi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    sub rsp,120h
    movdqu [rsp+20h],xmm0
    movdqu [rsp+30h],xmm1
    movdqu [rsp+40h],xmm2
    movdqu [rsp+50h],xmm3
    movdqu [rsp+60h],xmm4
    movdqu [rsp+70h],xmm5
    movdqu [rsp+80h],xmm6
    movdqu [rsp+90h],xmm7
    movdqu [rsp+0A0h],xmm8
    movdqu [rsp+0B0h],xmm9
    movdqu [rsp+0C0h],xmm10
    movdqu [rsp+0D0h],xmm11
    movdqu [rsp+0E0h],xmm12
    movdqu [rsp+0F0h],xmm13
    movdqu [rsp+100h],xmm14
    movdqu [rsp+110h],xmm15
    call OrderStuff
    movdqu xmm0,[rsp+20h]
    movdqu xmm1,[rsp+30h]
    movdqu xmm2,[rsp+40h]
    movdqu xmm3,[rsp+50h]
    movdqu xmm4,[rsp+60h]
    movdqu xmm5,[rsp+70h]
    movdqu xmm6,[rsp+80h]
    movdqu xmm7,[rsp+90h]
    movdqu xmm8,[rsp+0A0h]
    movdqu xmm9,[rsp+0B0h]
    movdqu xmm10,[rsp+0C0h]
    movdqu xmm11,[rsp+0D0h]
    movdqu xmm12,[rsp+0E0h]
    movdqu xmm13,[rsp+0F0h]
    movdqu xmm14,[rsp+100h]
    movdqu xmm15,[rsp+110h]
    add rsp,120h
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rsi
    pop rdi
    pop rdx
    pop rcx
    pop rbx
    pop rax

codeI:
	mov rax,rsp
    push rbp
    push rdi
    push r13
    lea rbp,[rax-00000148h]
    jmp [JumpBack8]

MainThread3 ENDP
END