; =============================================================================
; Stage 2 Bootloader (loaded at 0x7E00)
;
; Responsibilities:
;   1. Confirm Stage 2 execution in 16-bit real mode.
;   2. Load flat 32-bit Global Descriptor Table (GDT).
;   3. Transition CPU from 16-bit Real Mode to 32-bit Protected Mode (CR0.PE=1).
;   4. Write status message to VGA text memory (0xB8000) and prepare
;      protected-mode handoff (0x00100000 standard Linux bzImage code32_start).
; =============================================================================

BITS 16
ORG 0x7E00

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

stage2_entry:
    mov [boot_drive_s2], dl

    mov si, msg_stage2
    call print_rm

    cli
    lgdt [gdt_descriptor]

    ; Enter 32-bit protected mode
    mov eax, cr0
    or eax, 0x00000001
    mov cr0, eax

    ; Far jump flushes prefetch queue and loads CS with 32-bit code selector
    jmp CODE_SEG:pm_entry

print_rm:
    push ax
    push bx
.next:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp .next
.done:
    pop bx
    pop ax
    ret

boot_drive_s2: db 0
msg_stage2:    db "[stage2] Switching to 32-bit Protected Mode...", 13, 10, 0

; -----------------------------------------------------------------------------
; Flat 32-bit GDT (Null, Ring-0 Code 0..4GB, Ring-0 Data 0..4GB)
; -----------------------------------------------------------------------------
align 8
gdt_start:
    dq 0x0000000000000000   ; Null descriptor

gdt_code:
    dw 0xFFFF               ; Limit 0..15
    dw 0x0000               ; Base 0..15
    db 0x00                 ; Base 16..23
    db 10011010b            ; Access: Present, Ring 0, Code, Readable
    db 11001111b            ; Flags: 4KB granularity, 32-bit + Limit 16..19
    db 0x00                 ; Base 24..31

gdt_data:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b            ; Access: Present, Ring 0, Data, Writable
    db 11001111b
    db 0x00
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

; -----------------------------------------------------------------------------
; 32-bit Protected Mode Entry
; -----------------------------------------------------------------------------
BITS 32
pm_entry:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x00090000

    ; Print confirmation banner to VGA text buffer (0xB8000, line 3)
    mov esi, msg_pm_ok
    mov edi, 0xB8000 + (3 * 80 * 2)
    mov ah, 0x0A            ; Bright green on black
.vga_loop:
    lodsb
    test al, al
    jz .pm_halt
    mov [edi], ax
    add edi, 2
    jmp .vga_loop

.pm_halt:
    ; In a full disk image with bzImage loaded at 0x100000 and boot_params in ESI,
    ; control transfers via: jmp 0x00100000
    cli
    hlt
    jmp .pm_halt

msg_pm_ok: db "[stage2] 32-bit Protected Mode active! Ready for Linux/Multiboot kernel handoff.", 0

times (8 * 512) - ($ - $$) db 0
