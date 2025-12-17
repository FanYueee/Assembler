#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
SIC/XE Assembler with Literals - Two-Pass Assembler (Q3 - 80分)
輸入: Figure 2.9
輸出: Figure 2.10 (Assembly Listing with Literals)

支援功能:
- Format 1, 2, 3, 4 指令
- 立即定址 (#), 間接定址 (@), 索引定址 (,X)
- PC-relative, Base-relative 定址
- Literals (=C'...', =X'...')
- LTORG 指令
- EQU 指令 (支援 * 和表達式)
"""

import sys
import re

# =============================================================================
# OPTAB: SIC/XE 操作碼表 (Opcode, Format)
# =============================================================================
OPTAB = {
    # Format 3/4 指令
    'ADD':   (0x18, 3), 'ADDF':  (0x58, 3), 'AND':   (0x40, 3),
    'COMP':  (0x28, 3), 'COMPF': (0x88, 3), 'DIV':   (0x24, 3),
    'DIVF':  (0x64, 3), 'J':     (0x3C, 3), 'JEQ':   (0x30, 3),
    'JGT':   (0x34, 3), 'JLT':   (0x38, 3), 'JSUB':  (0x48, 3),
    'LDA':   (0x00, 3), 'LDB':   (0x68, 3), 'LDCH':  (0x50, 3),
    'LDF':   (0x70, 3), 'LDL':   (0x08, 3), 'LDS':   (0x6C, 3),
    'LDT':   (0x74, 3), 'LDX':   (0x04, 3), 'LPS':   (0xD0, 3),
    'MUL':   (0x20, 3), 'MULF':  (0x60, 3), 'OR':    (0x44, 3),
    'RD':    (0xD8, 3), 'RSUB':  (0x4C, 3), 'SSK':   (0xEC, 3),
    'STA':   (0x0C, 3), 'STB':   (0x78, 3), 'STCH':  (0x54, 3),
    'STF':   (0x80, 3), 'STI':   (0xD4, 3), 'STL':   (0x14, 3),
    'STS':   (0x7C, 3), 'STSW':  (0xE8, 3), 'STT':   (0x84, 3),
    'STX':   (0x10, 3), 'SUB':   (0x1C, 3), 'SUBF':  (0x5C, 3),
    'TD':    (0xE0, 3), 'TIX':   (0x2C, 3), 'WD':    (0xDC, 3),

    # Format 2 指令
    'ADDR':  (0x90, 2), 'CLEAR': (0xB4, 2), 'COMPR': (0xA0, 2),
    'DIVR':  (0x9C, 2), 'MULR':  (0x98, 2), 'RMO':   (0xAC, 2),
    'SHIFTL':(0xA4, 2), 'SHIFTR':(0xA8, 2), 'SUBR':  (0x94, 2),
    'SVC':   (0xB0, 2), 'TIXR':  (0xB8, 2),

    # Format 1 指令
    'FIX':   (0xC4, 1), 'FLOAT': (0xC0, 1), 'HIO':   (0xF4, 1),
    'NORM':  (0xC8, 1), 'SIO':   (0xF0, 1), 'TIO':   (0xF8, 1),
}

REGISTERS = {
    'A': 0, 'X': 1, 'L': 2, 'B': 3, 'S': 4, 'T': 5, 'F': 6,
    'PC': 8, 'SW': 9
}

DIRECTIVES = ['START', 'END', 'BYTE', 'WORD', 'RESW', 'RESB', 'BASE', 'NOBASE', 'LTORG', 'EQU']


# =============================================================================
# 輔助函數
# =============================================================================
def parse_line(line):
    """解析一行原始碼"""
    line = line.rstrip('\r\n')
    if not line.strip():
        return None, None, None

    fields = line.split('\t')
    fields = [f.strip() for f in fields]

    label, opcode, operand = None, None, None

    # 處理註解
    if len(fields) > 0 and fields[0] == '.':
        return None, '.', ' '.join(fields[1:]) if len(fields) > 1 else ''

    non_empty = [f for f in fields if f]
    if not non_empty:
        return None, None, None

    first = non_empty[0]
    first_parts = first.split()

    def is_opcode(s):
        s_clean = s[1:] if s.startswith('+') else s
        return s_clean in OPTAB or s_clean in DIRECTIVES

    if len(first_parts) >= 2:
        if is_opcode(first_parts[1]):
            label = first_parts[0]
            opcode = first_parts[1]
            if len(first_parts) > 2:
                operand = ' '.join(first_parts[2:])
            elif len(non_empty) > 1:
                operand = non_empty[1]
            return label, opcode, operand
        elif is_opcode(first_parts[0]):
            opcode = first_parts[0]
            operand = ' '.join(first_parts[1:])
            return label, opcode, operand

    if is_opcode(first):
        opcode = first
        if len(non_empty) > 1:
            operand = non_empty[1]
    else:
        label = first
        if len(non_empty) > 1:
            second = non_empty[1]
            second_parts = second.split()
            if second_parts:
                opcode = second_parts[0]
                if len(second_parts) > 1:
                    operand = ' '.join(second_parts[1:])
                elif len(non_empty) > 2:
                    operand = non_empty[2]

    return label, opcode, operand


def get_byte_length(operand):
    """計算 BYTE 運算元的長度"""
    if operand.startswith("C'") and operand.endswith("'"):
        return len(operand) - 3
    elif operand.startswith("X'") and operand.endswith("'"):
        return (len(operand) - 3) // 2
    return 0


def get_byte_value(operand):
    """將 BYTE 運算元轉換為十六進位值"""
    if operand.startswith("C'") and operand.endswith("'"):
        chars = operand[2:-1]
        return ''.join(format(ord(c), '02X') for c in chars)
    elif operand.startswith("X'") and operand.endswith("'"):
        return operand[2:-1].upper()
    return ''


def get_literal_length(literal):
    """計算 literal 的長度"""
    if literal.startswith("=C'") and literal.endswith("'"):
        return len(literal) - 4  # =C'...'
    elif literal.startswith("=X'") and literal.endswith("'"):
        return (len(literal) - 4) // 2
    return 0


def get_literal_value(literal):
    """將 literal 轉換為十六進位值"""
    if literal.startswith("=C'") and literal.endswith("'"):
        chars = literal[3:-1]
        return ''.join(format(ord(c), '02X') for c in chars)
    elif literal.startswith("=X'") and literal.endswith("'"):
        return literal[3:-1].upper()
    return ''


# =============================================================================
# SIC/XE 組譯器 (支援 Literals)
# =============================================================================
class SICXELiteralAssembler:
    def __init__(self):
        self.symbol_table = {}
        self.literal_table = {}       # literal -> {'address': addr, 'length': len, 'value': hex_value}
        self.literal_pool = []        # 待處理的 literals
        self.intermediate = []
        self.program_name = ''
        self.start_address = 0
        self.program_length = 0
        self.first_exec_addr = 0
        self.line_number = 5
        self.base_register = None

    def evaluate_expression(self, expr, locctr):
        """計算表達式的值 (支援 *, 符號, 和簡單運算)"""
        expr = expr.strip()

        # 處理 * (當前位址)
        if expr == '*':
            return locctr

        # 處理減法表達式 (如 BUFEND-BUFFER)
        if '-' in expr:
            parts = expr.split('-')
            if len(parts) == 2:
                left = parts[0].strip()
                right = parts[1].strip()
                left_val = self.symbol_table.get(left, 0)
                right_val = self.symbol_table.get(right, 0)
                return left_val - right_val

        # 處理加法表達式
        if '+' in expr:
            parts = expr.split('+')
            if len(parts) == 2:
                left = parts[0].strip()
                right = parts[1].strip()
                left_val = self.symbol_table.get(left, 0) if not left.isdigit() else int(left)
                right_val = self.symbol_table.get(right, 0) if not right.isdigit() else int(right)
                return left_val + right_val

        # 單純符號
        if expr in self.symbol_table:
            return self.symbol_table[expr]

        # 數字
        if expr.isdigit():
            return int(expr)

        return 0

    def process_ltorg(self, locctr):
        """處理 LTORG: 將待處理的 literals 分配位址"""
        ltorg_items = []
        for literal in self.literal_pool:
            if literal not in self.literal_table or self.literal_table[literal].get('address') is None:
                length = get_literal_length(literal)
                value = get_literal_value(literal)
                self.literal_table[literal] = {
                    'address': locctr,
                    'length': length,
                    'value': value
                }
                ltorg_items.append({
                    'loc': locctr,
                    'literal': literal,
                    'length': length,
                    'value': value
                })
                locctr += length
        self.literal_pool = []
        return locctr, ltorg_items

    def pass1(self, lines):
        """Pass 1: 建立符號表和字面值表"""
        locctr = 0

        for line in lines:
            label, opcode, operand = parse_line(line)

            if opcode is None and label is None:
                continue

            # START
            if opcode == 'START':
                self.program_name = label if label else 'PROG'
                self.start_address = int(operand, 16) if operand else 0
                locctr = self.start_address

                self.intermediate.append({
                    'line': self.line_number,
                    'loc': locctr,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 5
                continue

            # END
            if opcode == 'END':
                # 處理剩餘的 literals
                locctr, ltorg_items = self.process_ltorg(locctr)
                for item in ltorg_items:
                    self.intermediate.append({
                        'line': None,
                        'loc': item['loc'],
                        'label': '*',
                        'opcode': item['literal'],
                        'operand': None,
                        'is_literal': True
                    })

                self.program_length = locctr - self.start_address
                if operand:
                    self.first_exec_addr = self.symbol_table.get(operand, self.start_address)
                else:
                    self.first_exec_addr = self.start_address

                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                break

            # 註解
            if opcode == '.':
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': None,
                    'opcode': '.',
                    'operand': operand
                })
                self.line_number += 5
                continue

            # BASE / NOBASE
            if opcode == 'BASE':
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 1
                continue

            if opcode == 'NOBASE':
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 1
                continue

            # LTORG
            if opcode == 'LTORG':
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                # 處理 literals
                locctr, ltorg_items = self.process_ltorg(locctr)
                for item in ltorg_items:
                    self.intermediate.append({
                        'line': None,
                        'loc': item['loc'],
                        'label': '*',
                        'opcode': item['literal'],
                        'operand': None,
                        'is_literal': True
                    })
                self.line_number += 5
                continue

            # EQU
            if opcode == 'EQU':
                if label:
                    value = self.evaluate_expression(operand, locctr)
                    self.symbol_table[label] = value
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': value if label else None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 1
                continue

            current_loc = locctr

            # 處理 label
            if label:
                self.symbol_table[label] = locctr

            # 檢查 operand 是否包含 literal
            if operand and operand.startswith('='):
                # 清理 operand (移除可能的 ,X)
                literal = operand.split(',')[0].strip()
                if literal not in self.literal_table:
                    self.literal_table[literal] = {'address': None, 'length': get_literal_length(literal)}
                    self.literal_pool.append(literal)

            # 計算指令長度
            inst_length = 0
            pure_opcode = opcode[1:] if opcode and opcode.startswith('+') else opcode

            if opcode and opcode.startswith('+'):
                inst_length = 4
            elif pure_opcode in OPTAB:
                fmt = OPTAB[pure_opcode][1]
                inst_length = fmt
            elif opcode == 'WORD':
                inst_length = 3
            elif opcode == 'RESW':
                inst_length = 3 * int(operand)
            elif opcode == 'RESB':
                inst_length = int(operand)
            elif opcode == 'BYTE':
                inst_length = get_byte_length(operand)

            self.intermediate.append({
                'line': self.line_number,
                'loc': current_loc,
                'label': label,
                'opcode': opcode,
                'operand': operand
            })

            locctr += inst_length

            # 調整行號
            if opcode in ['BASE', 'NOBASE', 'EQU']:
                self.line_number += 1
            elif pure_opcode in OPTAB and OPTAB[pure_opcode][1] == 2:
                self.line_number += 2
            elif opcode and opcode.startswith('+'):
                self.line_number += 2
            else:
                self.line_number += 5

    def pass2(self):
        """Pass 2: 產生目的碼"""
        results = []
        self.base_register = None

        for item in self.intermediate:
            opcode = item.get('opcode')
            operand = item.get('operand')
            loc = item.get('loc')
            object_code = ''

            # Literal 項目
            if item.get('is_literal'):
                literal = item['opcode']
                object_code = get_literal_value(literal)
                results.append({**item, 'object_code': object_code})
                continue

            # 不產生目的碼的指令
            if opcode in ['.', 'START', 'END', 'RESW', 'RESB', 'LTORG', 'EQU']:
                results.append({**item, 'object_code': ''})
                continue

            # BASE
            if opcode == 'BASE':
                if operand in self.symbol_table:
                    self.base_register = self.symbol_table[operand]
                results.append({**item, 'object_code': ''})
                continue

            # NOBASE
            if opcode == 'NOBASE':
                self.base_register = None
                results.append({**item, 'object_code': ''})
                continue

            # WORD
            if opcode == 'WORD':
                value = int(operand)
                object_code = format(value & 0xFFFFFF, '06X')
                results.append({**item, 'object_code': object_code})
                continue

            # BYTE
            if opcode == 'BYTE':
                object_code = get_byte_value(operand)
                results.append({**item, 'object_code': object_code})
                continue

            # 處理指令
            is_format4 = opcode and opcode.startswith('+')
            pure_opcode = opcode[1:] if is_format4 else opcode

            if pure_opcode not in OPTAB:
                results.append({**item, 'object_code': ''})
                continue

            op, fmt = OPTAB[pure_opcode]

            # Format 1
            if fmt == 1:
                object_code = format(op, '02X')
                results.append({**item, 'object_code': object_code})
                continue

            # Format 2
            if fmt == 2:
                r1, r2 = 0, 0
                if operand:
                    parts = operand.replace(' ', '').split(',')
                    if parts[0] in REGISTERS:
                        r1 = REGISTERS[parts[0]]
                    if len(parts) > 1 and parts[1] in REGISTERS:
                        r2 = REGISTERS[parts[1]]
                object_code = format(op, '02X') + format(r1, '01X') + format(r2, '01X')
                results.append({**item, 'object_code': object_code})
                continue

            # Format 3/4
            object_code = self.generate_format3_4(item, is_format4)
            results.append({**item, 'object_code': object_code})

        return results

    def generate_format3_4(self, item, is_format4):
        """產生 Format 3/4 指令的目的碼"""
        opcode = item['opcode']
        operand = item.get('operand', '')
        loc = item['loc']

        pure_opcode = opcode[1:] if is_format4 else opcode
        op, _ = OPTAB[pure_opcode]

        n, i, x, b, p, e = 1, 1, 0, 0, 0, 0
        if is_format4:
            e = 1

        pc = loc + (4 if is_format4 else 3)

        # RSUB
        if pure_opcode == 'RSUB':
            if is_format4:
                return format((op + 3) << 24, '08X')
            else:
                return format((op + 3) << 16, '06X')

        target_addr = 0
        original_operand = operand

        if operand:
            # Literal
            if operand.startswith('='):
                n, i = 1, 1
                literal = operand.split(',')[0].strip()
                if ',X' in operand or ', X' in operand:
                    x = 1
                if literal in self.literal_table:
                    target_addr = self.literal_table[literal]['address']

            # 立即定址 #
            elif operand.startswith('#'):
                n, i = 0, 1
                operand = operand[1:]
                if operand.isdigit():
                    target_addr = int(operand)
                elif operand in self.symbol_table:
                    target_addr = self.symbol_table[operand]

            # 間接定址 @
            elif operand.startswith('@'):
                n, i = 1, 0
                operand = operand[1:]
                if operand in self.symbol_table:
                    target_addr = self.symbol_table[operand]

            # 簡單定址
            else:
                n, i = 1, 1
                if ',X' in operand or ', X' in operand:
                    x = 1
                    operand = operand.replace(', X', '').replace(',X', '').strip()

                if operand in self.symbol_table:
                    target_addr = self.symbol_table[operand]

        # 計算位移
        disp = 0

        if is_format4:
            disp = target_addr
            b, p = 0, 0
        else:
            # 判斷是否為立即定址常數
            is_immediate_constant = (original_operand.startswith('#') and
                                     original_operand[1:].isdigit())

            if n == 0 and i == 1 and is_immediate_constant:
                disp = target_addr
                b, p = 0, 0
            else:
                # PC-relative
                pc_disp = target_addr - pc
                if -2048 <= pc_disp <= 2047:
                    disp = pc_disp & 0xFFF
                    p = 1
                    b = 0
                elif self.base_register is not None:
                    base_disp = target_addr - self.base_register
                    if 0 <= base_disp <= 4095:
                        disp = base_disp & 0xFFF
                        b = 1
                        p = 0
                    else:
                        disp = target_addr & 0xFFF
                else:
                    disp = target_addr & 0xFFF

        # 組合目的碼
        if is_format4:
            byte1 = (op & 0xFC) | (n << 1) | i
            byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 16) & 0x0F)
            byte34 = disp & 0xFFFF
            return format(byte1, '02X') + format(byte2, '02X') + format(byte34, '04X')
        else:
            byte1 = (op & 0xFC) | (n << 1) | i
            byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 8) & 0x0F)
            byte3 = disp & 0xFF
            return format(byte1, '02X') + format(byte2, '02X') + format(byte3, '02X')

    def format_listing(self, results):
        """產生組譯列表"""
        output = []
        output.append("Line \tLoc \t   Source statement\t \tObject code")
        output.append("")

        for item in results:
            line = str(item.get('line', '')) if item.get('line') else ''

            if item.get('loc') is not None:
                loc = format(item['loc'], '04X')
            else:
                loc = ''

            label = item.get('label', '') or ''
            opcode = item.get('opcode', '') or ''
            operand = item.get('operand', '') or ''

            # Literal 項目
            if item.get('is_literal'):
                source = f"{label}      {opcode}"
            elif opcode == '.':
                source = f".\t{operand}" if operand else "."
            else:
                source = f"{label} \t{opcode} \t{operand}"

            object_code = item.get('object_code', '')
            output.append(f"{line} \t{loc} \t{source} \t\t{object_code}")

        return '\n'.join(output)

    def assemble(self, input_file):
        """執行組譯"""
        with open(input_file, 'r', encoding='utf-8') as f:
            lines = f.readlines()

        print(f"Assembling {input_file}...")
        print()

        # Pass 1
        self.pass1(lines)

        print("=== Symbol Table ===")
        for sym, addr in sorted(self.symbol_table.items(), key=lambda x: x[1]):
            print(f"  {sym}: {format(addr, '04X')}")
        print()

        print("=== Literal Table ===")
        for lit, info in self.literal_table.items():
            addr = info.get('address', 'N/A')
            addr_str = format(addr, '04X') if addr is not None else 'N/A'
            print(f"  {lit}: {addr_str}")
        print()

        # Pass 2
        results = self.pass2()

        # 產生組譯列表
        listing = self.format_listing(results)
        print("=== Assembly Listing ===")
        print(listing)
        print()

        return listing


def main():
    input_file = 'Figure2.9.txt'
    if len(sys.argv) > 1:
        input_file = sys.argv[1]

    assembler = SICXELiteralAssembler()
    listing = assembler.assemble(input_file)

    with open('output_listing.txt', 'w', encoding='utf-8') as f:
        f.write(listing)

    print("Output written to output_listing.txt")


if __name__ == '__main__':
    main()
