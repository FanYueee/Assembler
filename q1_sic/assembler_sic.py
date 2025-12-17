#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
SIC Assembler - Two-Pass Assembler (Q1 - 70分)
輸入: Figure 2.1
輸出: Figure 2.2 (Assembly Listing) + Figure 2.3 (Object Program)
"""

import sys

# OPtabel
OPTAB = {
    'ADD':  0x18,
    'AND':  0x40,
    'COMP': 0x28,
    'DIV':  0x24,
    'J':    0x3C,
    'JEQ':  0x30,
    'JGT':  0x34,
    'JLT':  0x38,
    'JSUB': 0x48,
    'LDA':  0x00,
    'LDCH': 0x50,
    'LDL':  0x08,
    'LDX':  0x04,
    'MUL':  0x20,
    'OR':   0x44,
    'RD':   0xD8,
    'RSUB': 0x4C,
    'STA':  0x0C,
    'STCH': 0x54,
    'STL':  0x14,
    'STSW': 0xE8,
    'STX':  0x10,
    'SUB':  0x1C,
    'TD':   0xE0,
    'TIX':  0x2C,
    'WD':   0xDC,
}

DIRECTIVES = ['START', 'END', 'BYTE', 'WORD', 'RESW', 'RESB']


# 輔助函數
def parse_line(line):
    """解析一行原始碼，回傳 (label, opcode, operand)"""
    line = line.rstrip('\r\n')
    if not line.strip():
        return None, None, None

    # 以 Tab 分割
    fields = line.split('\t')
    fields = [f.strip() for f in fields]

    # 移除空欄位但保留位置資訊
    label, opcode, operand = None, None, None

    # 處理註解
    if len(fields) > 0 and fields[0] == '.':
        return None, '.', ' '.join(fields[1:]) if len(fields) > 1 else ''

    # 找出各欄位
    non_empty = [f for f in fields if f]

    if not non_empty:
        return None, None, None

    # 判斷第一個欄位是 label 還是 opcode
    first = non_empty[0]

    # 處理第一個欄位可能包含空格的情況
    first_parts = first.split()
    if len(first_parts) >= 2:
        # 檢查第二部分是否為 opcode
        if first_parts[1] in OPTAB or first_parts[1] in DIRECTIVES:
            label = first_parts[0]
            opcode = first_parts[1]
            if len(first_parts) > 2:
                operand = ' '.join(first_parts[2:])
            elif len(non_empty) > 1:
                operand = non_empty[1]
            return label, opcode, operand

    # 檢查是否為 opcode
    if first in OPTAB or first in DIRECTIVES or first == '.':
        opcode = first
        if len(non_empty) > 1:
            operand = non_empty[1]
    else:
        label = first
        if len(non_empty) > 1:
            # 第二個欄位可能也包含空格
            second = non_empty[1]
            second_parts = second.split()
            if len(second_parts) >= 1:
                opcode = second_parts[0]
                if len(second_parts) > 1:
                    operand = ' '.join(second_parts[1:])
                elif len(non_empty) > 2:
                    operand = non_empty[2]

    return label, opcode, operand

# 處理byte指令 計算
def get_byte_length(operand):
    if operand.startswith("C'") and operand.endswith("'"):
        return len(operand) - 3
    elif operand.startswith("X'") and operand.endswith("'"):
        return (len(operand) - 3) // 2
    return 0


def get_byte_value(operand):
    if operand.startswith("C'") and operand.endswith("'"):
        chars = operand[2:-1]
        return ''.join(format(ord(c), '02X') for c in chars)
    elif operand.startswith("X'") and operand.endswith("'"):
        return operand[2:-1].upper()
    return ''


# SIC 組譯器
class SICAssembler:
    def __init__(self):
        self.symbol_table = {}      # 符號表
        self.intermediate = []      # 中間檔案
        self.program_name = ''      # 程式名稱
        self.start_address = 0      # 起始位址
        self.program_length = 0     # 程式長度
        self.first_exec_addr = 0    # 第一個執行指令位址
        self.line_number = 5        # 行號

    def pass1(self, lines):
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

            current_loc = locctr

            # 處理 label
            if label:
                if label in self.symbol_table:
                    print(f"Error: Duplicate symbol '{label}'")
                else:
                    self.symbol_table[label] = locctr

            # 計算指令長度
            inst_length = 0
            if opcode in OPTAB:
                inst_length = 3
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
            self.line_number += 5

    def pass2(self):
        """Pass 2: 產生目的碼"""
        results = []

        for item in self.intermediate:
            opcode = item.get('opcode')
            operand = item.get('operand')
            object_code = ''

            # 不產生目的碼的指令
            if opcode in ['.', 'START', 'END', 'RESW', 'RESB']:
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

            # 一般指令
            if opcode in OPTAB:
                op = OPTAB[opcode]
                addr = 0
                indexed = False

                if operand:
                    # 檢查索引定址
                    if ',X' in operand:
                        operand_clean = operand.replace(',X', '').strip()
                        indexed = True
                    else:
                        operand_clean = operand.strip()

                    # 查詢符號表
                    if operand_clean in self.symbol_table:
                        addr = self.symbol_table[operand_clean]
                    elif operand_clean.isdigit():
                        addr = int(operand_clean)

                # 組合目的碼 (SIC 格式: opcode + x + address)
                # 最高位元是 indexed bit
                if indexed:
                    addr = addr | 0x8000  # 設定 x bit

                object_code = format(op, '02X') + format(addr, '04X')
                results.append({**item, 'object_code': object_code})
                continue

            results.append({**item, 'object_code': ''})

        return results

    def format_listing(self, results):
        """產生組譯列表 (Figure 2.2 格式)"""
        output = []
        output.append("Line \tLoc \tSource statement \t\tObject code ")
        output.append("")

        for item in results:
            line = str(item.get('line', '')) if item.get('line') else ''
            loc = format(item['loc'], 'X') if item.get('loc') is not None else ''

            label = item.get('label', '') or ''
            opcode = item.get('opcode', '') or ''
            operand = item.get('operand', '') or ''

            # 處理註解
            if opcode == '.':
                source = f".\t{operand}" if operand else "."
            else:
                source = f"{label} \t{opcode}\t {operand}"

            object_code = item.get('object_code', '')

            output.append(f"{line} \t{loc} \t{source} \t{object_code}")

        return '\n'.join(output)

    def generate_object_program(self, results):
        """產生目的程式 (Figure 2.3 格式)"""
        records = []

        # H Record: H + 程式名稱 + 空格 + 起始位址(6) + 程式長度(6)
        # 根據 Figure 2.3 格式
        h_record = f"H{self.program_name} {format(self.start_address, '06X')}{format(self.program_length, '06X')}"
        records.append(h_record)
        records.append("")

        # T Records
        # 收集有目的碼的項目
        code_items = []
        for item in results:
            if item.get('object_code') and item.get('loc') is not None:
                code_items.append((item['loc'], item['object_code']))

        # 產生 T Records (每個最多 30 bytes = 60 hex chars)
        i = 0
        while i < len(code_items):
            record_start = code_items[i][0]
            current_record = ''
            expected_next = record_start

            while i < len(code_items):
                loc, obj_code = code_items[i]
                code_len = len(obj_code) // 2

                # 檢查是否連續
                if loc != expected_next:
                    break

                # 檢查是否超過 30 bytes
                if len(current_record) // 2 + code_len > 30:
                    break

                current_record += obj_code
                expected_next = loc + code_len
                i += 1

            if current_record:
                rec_len = format(len(current_record) // 2, '02X')
                t_record = f"T{format(record_start, '06X')}{rec_len}{current_record}"
                records.append(t_record)

        records.append("")

        # E Record: E + 第一個執行指令位址(6)
        e_record = f"E{format(self.first_exec_addr, '06X')}"
        records.append(e_record)

        return '\n'.join(records)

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

        # Pass 2
        results = self.pass2()

        # 產生組譯列表
        listing = self.format_listing(results)
        print("=== Assembly Listing ===")
        print(listing)
        print()

        # 產生目的程式
        object_program = self.generate_object_program(results)
        print("=== Object Program ===")
        print(object_program)
        print()

        return listing, object_program


def main():
    input_file = 'Figure2.1.txt'
    if len(sys.argv) > 1:
        input_file = sys.argv[1]

    assembler = SICAssembler()
    listing, object_program = assembler.assemble(input_file)

    # 寫入檔案
    with open('output_listing.txt', 'w', encoding='utf-8') as f:
        f.write(listing)

    with open('output_object.txt', 'w', encoding='utf-8') as f:
        f.write(object_program)

    print("Output written to output_listing.txt and output_object.txt")


if __name__ == '__main__':
    main()
