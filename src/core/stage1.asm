; =============================================================================
; Stage 1 Bootloader (512-byte Master Boot Record at 0x7C00)
; Reference: Coding a GRUB bootloader for booting Linux (x86 BIOS/MBR flow)
;
; Responsibilities:
;   1. Initialize real-mode segments and stack below 0x7C00.
;   2. Print boot banner via BIOS INT 10h teletype.
;   3. Enable A20 address line (fast A20 gate via port 0x92).
;   4. Load Stage 2 sectors from disk via BIOS INT 13h Extended Read (AH=42h)
;      using a Disk Address Packet (DAP) to 0x0000:0x7E00.
;   5. Jump to Stage 2 preserving BIOS boot drive number in DL.
; =============================================================================

BITS 16
ORG 0x7C00

STAGE2_LOAD_SEG   equ 0x0000
STAGE2_LOAD_OFF   equ 0x7E00
STAGE2_LBA_START  equ 1
STAGE2_SECTORS    equ 8

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [boot_drive], dl

    mov si, msg_stage1
    call print_string

    ; Enable Fast A20 gate
    in al, 0x92
    or al, 0x02
    and al, 0xFE
    out 0x92, al

    ; Check INT 13h LBA extensions
    mov ah, 0x41
    mov bx, 0x55AA
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    ; Read Stage 2 via Disk Address Packet (INT 13h AH=42h)
    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    mov dl, [boot_drive]
    jmp STAGE2_LOAD_SEG:STAGE2_LOAD_OFF

disk_error:
    mov si, msg_disk_err
    call print_string
.halt:
    cli
    hlt
    jmp .halt

print_string:
    push ax
    push bx
.loop:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp .loop
.done:
    pop bx
    pop ax
    ret

boot_drive: db 0

; 16-byte BIOS INT 13h Disk Address Packet
align 4
dap:
    db 0x10                 ; size of DAP (16 bytes)
    db 0x00                 ; reserved
    dw STAGE2_SECTORS       ; number of sectors to transfer
    dw STAGE2_LOAD_OFF      ; transfer buffer offset
    dw STAGE2_LOAD_SEG      ; transfer buffer segment
    dq STAGE2_LBA_START     ; starting 64-bit LBA

msg_stage1:   db "[stage1] MBR loaded at 0x7C00, reading stage2...", 13, 10, 0
msg_disk_err: db "[stage1] Disk read error! Halting.", 13, 10, 0

; Pad to partition table offset (446 bytes), leave 64 bytes for MBR partitions,
; and end with the mandatory BIOS boot signature 0x55 0xAA.
times 446 - ($ - $$) db 0
times 64 db 0
dw 0xAA55
