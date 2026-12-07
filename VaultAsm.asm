; VaultAsm.asm - 32-bit MASM procedures called from C++ (cdecl)
;
;   int  VerifyPin(const char* entered, const char* correct)  -> 1 if equal, 0 if not
;   void EncryptBuffer(char* text, unsigned int length)       -> ROT47
;   void DecryptBuffer(char* text, unsigned int length)       -> ROT47 (same operation)
;   unsigned int ComputeChecksum(const char* text, unsigned int length) -> 0..9999
;
; cdecl: after "push ebp / mov ebp, esp":
;   [ebp+8] = 1st argument, [ebp+12] = 2nd argument, result goes in EAX.
; ESI and EDI must be saved and restored.

.386
.model flat
option casemap:none
.code

PUBLIC _VerifyPin
_VerifyPin PROC
    push ebp
    mov ebp, esp
    push esi
    push edi
    mov esi, [ebp+8]        ; ESI -> entered PIN
    mov edi, [ebp+12]       ; EDI -> correct PIN
V_LOOP:
    mov al, [esi]
    cmp al, [edi]
    jne V_WRONG
    test al, al             ; equal: is it the end of the string (0)?
    jz V_RIGHT
    inc esi
    inc edi
    jmp V_LOOP
V_RIGHT:
    mov eax, 1
    jmp V_DONE
V_WRONG:
    mov eax, 0
V_DONE:
    pop edi
    pop esi
    mov esp, ebp
    pop ebp
    ret
_VerifyPin ENDP

; ROT47 works on the printable ASCII range 33 ('!') to 126 ('~'), which is 94 characters.
; Each one moves forward by 47. Going past 126 wraps back by 94.
; Because 47 + 47 = 94, doing it twice gives the original text, so encrypt and decrypt are the same.
; Space (32) and anything outside 33-126 stay unchanged.
PUBLIC _EncryptBuffer
_EncryptBuffer PROC
    push ebp
    mov ebp, esp
    push esi
    mov esi, [ebp+8]        ; ESI -> text
    mov ecx, [ebp+12]       ; ECX = number of characters
E_LOOP:
    test ecx, ecx
    jz E_DONE
    mov al, [esi]
    cmp al, 33
    jb E_SAVE               ; below '!': leave it
    cmp al, 126
    ja E_SAVE               ; above '~': leave it
    add al, 47
    cmp al, 126
    jbe E_SAVE
    sub al, 94              ; wrapped past '~'
E_SAVE:
    mov [esi], al
    inc esi
    dec ecx
    jmp E_LOOP
E_DONE:
    pop esi
    mov esp, ebp
    pop ebp
    ret
_EncryptBuffer ENDP

PUBLIC _DecryptBuffer
_DecryptBuffer PROC
    push ebp
    mov ebp, esp
    push esi
    mov esi, [ebp+8]
    mov ecx, [ebp+12]
D_LOOP:
    test ecx, ecx
    jz D_DONE
    mov al, [esi]
    cmp al, 33
    jb D_SAVE
    cmp al, 126
    ja D_SAVE
    add al, 47
    cmp al, 126
    jbe D_SAVE
    sub al, 94
D_SAVE:
    mov [esi], al
    inc esi
    dec ecx
    jmp D_LOOP
D_DONE:
    pop esi
    mov esp, ebp
    pop ebp
    ret
_DecryptBuffer ENDP

; ComputeChecksum: returns a number from 0 to 9999 made from the characters of the text.
; Start with a secret value, then for every character: result = result * 31 + character.
; At the end the remainder after dividing by 10000 is returned in EAX.
PUBLIC _ComputeChecksum
_ComputeChecksum PROC
    push ebp
    mov ebp, esp
    push esi
    mov esi, [ebp+8]        ; ESI -> text
    mov ecx, [ebp+12]       ; ECX = number of characters
    mov eax, 4177           ; secret starting value
C_LOOP:
    test ecx, ecx
    jz C_END
    imul eax, eax, 31
    movzx edx, byte ptr [esi]
    add eax, edx
    inc esi
    dec ecx
    jmp C_LOOP
C_END:
    xor edx, edx
    mov ecx, 10000
    div ecx                 ; EDX = EAX mod 10000
    mov eax, edx
    pop esi
    mov esp, ebp
    pop ebp
    ret
_ComputeChecksum ENDP

END
