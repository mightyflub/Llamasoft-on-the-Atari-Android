// vj_rename.h - forced into the Virtual Jaguar core's files when Defender 2000 is built into the app (CMakeLists.txt):
// the core's 68000 (a Musashi of its own) has the same C names as the ST machine's Musashi; one program, so the
// core's get their own. The list: every global name both define (nm).
#pragma once
#define m68k_cycles_remaining vj_m68k_cycles_remaining
#define m68k_cycles_run vj_m68k_cycles_run
#define m68k_end_timeslice vj_m68k_end_timeslice
#define m68k_execute vj_m68k_execute
#define m68k_get_reg vj_m68k_get_reg
#define m68k_is_valid_instruction vj_m68k_is_valid_instruction
#define m68k_modify_timeslice vj_m68k_modify_timeslice
#define m68k_pulse_reset vj_m68k_pulse_reset
#define m68k_read_disassembler_16 vj_m68k_read_disassembler_16
#define m68k_read_disassembler_32 vj_m68k_read_disassembler_32
#define m68k_read_memory_16 vj_m68k_read_memory_16
#define m68k_read_memory_32 vj_m68k_read_memory_32
#define m68k_read_memory_8 vj_m68k_read_memory_8
#define m68k_set_irq vj_m68k_set_irq
#define m68k_set_reg vj_m68k_set_reg
#define m68k_write_memory_16 vj_m68k_write_memory_16
#define m68k_write_memory_32 vj_m68k_write_memory_32
#define m68k_write_memory_8 vj_m68k_write_memory_8
