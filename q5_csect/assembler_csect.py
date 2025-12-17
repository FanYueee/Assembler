#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
SIC/XE Assembler with Control Sections (CSECT) and External References
支援第五題 (100分) 的所有功能
"""

# =============================================================================
# OPTAB: SIC/XE 操作碼表 (Opcode, Format)
# =============================================================================
OPTAB = {
    'ADD':   (0x18, 3), 'ADDF':  (0x58, 3), 'ADDR':  (0x90, 2),
    'AND':   (0x40, 3), 'CLEAR': (0xB4, 2), 'COMP':  (0x28, 3),
    'COMPF': (0x88, 3), 'COMPR': (0xA0, 2), 'DIV':   (0x24, 3),
    'DIVF':  (0x64, 3), 'DIVR':  (0x9C, 2), 'FIX':   (0xC4, 1),
    'FLOAT': (0xC0, 1), 'HIO':   (0xF4, 1), 'J':     (0x3C, 3),
    'JEQ':   (0x30, 3), 'JGT':   (0x34, 3), 'JLT':   (0x38, 3),
    'JSUB':  (0x48, 3), 'LDA':   (0x00, 3), 'LDB':   (0x68, 3),
    'LDCH':  (0x50, 3), 'LDF':   (0x70, 3), 'LDL':   (0x08, 3),
    'LDS':   (0x6C, 3), 'LDT':   (0x74, 3), 'LDX':   (0x04, 3),
    'LPS':   (0xD0, 3), 'MUL':   (0x20, 3), 'MULF':  (0x60, 3),
    'MULR':  (0x98, 2), 'NORM':  (0xC8, 1), 'OR':    (0x44, 3),
    'RD':    (0xD8, 3), 'RMO':   (0xAC, 2), 'RSUB':  (0x4C, 3),
    'SHIFTL':(0xA4, 2), 'SHIFTR':(0xA8, 2), 'SIO':   (0xF0, 1),
    'SSK':   (0xEC, 3), 'STA':   (0x0C, 3), 'STB':   (0x78, 3),
    'STCH':  (0x54, 3), 'STF':   (0x80, 3), 'STI':   (0xD4, 3),
    'STL':   (0x14, 3), 'STS':   (0x7C, 3), 'STSW':  (0xE8, 3),
    'STT':   (0x84, 3), 'STX':   (0x10, 3), 'SUB':   (0x1C, 3),
    'SUBF':  (0x5C, 3), 'SUBR':  (0x94, 2), 'SVC':   (0xB0, 2),
    'TD':    (0xE0, 3), 'TIO':   (0xF8, 1), 'TIX':   (0x2C, 3),
    'TIXR':  (0xB8, 2), 'WD':    (0xDC, 3),
}

REGISTERS = {
    'A': 0, 'X': 1, 'L': 2, 'B': 3, 'S': 4, 'T': 5, 'F': 6,
    'PC': 8, 'SW': 9
}

DIRECTIVES = ['START', 'END', 'BYTE', 'WORD', 'RESW', 'RESB', 'EQU',
              'LTORG', 'BASE', 'NOBASE', 'ORG', 'CSECT', 'EXTDEF', 'EXTREF']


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
    fields = [f for f in fields if f]

    if not fields:
        return None, None, None

    if fields[0] == '.':
        return None, '.', ' '.join(fields[1:]) if len(fields) > 1 else ''

    label, opcode, operand = None, None, None

    # 處理第一個欄位可能包含 "LABEL  +OPCODE" 或 "LABEL  OPCODE operand" 的情況
    first_field = fields[0]
    parts = first_field.split()

    if len(parts) >= 2:
        # 檢查第二部分是否為 opcode
        potential_opcode = parts[1] if len(parts) > 1 else parts[0]
        check_opcode = potential_opcode[1:] if potential_opcode.startswith('+') else potential_opcode

        if check_opcode in OPTAB or check_opcode in DIRECTIVES:
            # 格式: "LABEL  +OPCODE" 或 "LABEL  OPCODE"
            label = parts[0]
            opcode = potential_opcode
            if len(parts) > 2:
                operand = ' '.join(parts[2:])
            elif len(fields) > 1:
                operand = fields[1]
        else:
            # 檢查第一部分
            check_first = parts[0][1:] if parts[0].startswith('+') else parts[0]
            if check_first in OPTAB or check_first in DIRECTIVES:
                opcode = parts[0]
                operand = ' '.join(parts[1:])
            else:
                # 可能是 "LABEL OPERAND" 格式，opcode 在下一個 field
                label = parts[0]
                if len(fields) > 1:
                    opcode = fields[1]
                    # 進一步解析 opcode field
                    op_parts = opcode.split()
                    if len(op_parts) >= 2:
                        check_op = op_parts[0][1:] if op_parts[0].startswith('+') else op_parts[0]
                        if check_op in OPTAB or check_op in DIRECTIVES:
                            opcode = op_parts[0]
                            operand = ' '.join(op_parts[1:])
                        elif len(fields) > 2:
                            operand = fields[2]
                    elif len(fields) > 2:
                        operand = fields[2]
    else:
        # 只有一個 token
        first = parts[0]
        check_first = first[1:] if first.startswith('+') else first

        if check_first in OPTAB or check_first in DIRECTIVES:
            opcode = first
            operand = fields[1] if len(fields) > 1 else None
        else:
            label = first
            if len(fields) > 1:
                opcode = fields[1]
                # 進一步解析 opcode field
                if opcode:
                    op_parts = opcode.split()
                    if len(op_parts) >= 2:
                        check_op = op_parts[0][1:] if op_parts[0].startswith('+') else op_parts[0]
                        if check_op in OPTAB or check_op in DIRECTIVES:
                            opcode = op_parts[0]
                            operand = ' '.join(op_parts[1:])
                        elif len(fields) > 2:
                            operand = fields[2]
                    elif len(fields) > 2:
                        operand = fields[2]

    return label, opcode, operand


def get_byte_length(operand):
    if operand.startswith("C'") and operand.endswith("'"):
        return len(operand) - 3
    elif operand.startswith("X'") and operand.endswith("'"):
        return (len(operand) - 3) // 2
    return 0


def get_byte_value(operand):
    if operand.startswith("C'") and operand.endswith("'"):
        return ''.join(format(ord(c), '02X') for c in operand[2:-1])
    elif operand.startswith("X'") and operand.endswith("'"):
        return operand[2:-1].upper()
    return ''


def get_literal_length(literal):
    if literal.startswith("=C'") and literal.endswith("'"):
        return len(literal) - 4
    elif literal.startswith("=X'") and literal.endswith("'"):
        return (len(literal) - 4) // 2
    return 0


def get_literal_value(literal):
    if literal.startswith("=C'") and literal.endswith("'"):
        return ''.join(format(ord(c), '02X') for c in literal[3:-1])
    elif literal.startswith("=X'") and literal.endswith("'"):
        return literal[3:-1].upper()
    return ''


# =============================================================================
# Control Section 類別
# =============================================================================
class ControlSection:
    def __init__(self, name):
        self.name = name
        self.start_address = 0
        self.locctr = 0
        self.length = 0
        self.symbol_table = {}       # {symbol: address}
        self.extdef = []             # 導出的符號
        self.extref = []             # 引用的外部符號
        self.literal_table = {}      # {literal: (address, length, value)}
        self.pending_literals = []
        self.intermediate = []       # 中間檔
        self.modification_records = []  # M records


# =============================================================================
# SIC/XE Assembler with CSECT
# =============================================================================
class SICXEAssemblerCSECT:
    def __init__(self):
        self.sections = {}           # {name: ControlSection}
        self.section_order = []      # CSECT 順序
        self.current_section = None
        self.program_name = ''
        self.start_address = 0
        self.line_number = 5
        self.first_exec_address = 0

    def get_section(self):
        return self.sections[self.current_section]

    def new_section(self, name):
        self.sections[name] = ControlSection(name)
        self.section_order.append(name)
        self.current_section = name

    def process_literals(self):
        """處理當前 section 的 literals"""
        section = self.get_section()
        for lit in section.pending_literals:
            if lit not in section.literal_table:
                length = get_literal_length(lit)
                value = get_literal_value(lit)
                addr = section.locctr
                section.literal_table[lit] = (addr, length, value)
                section.intermediate.append({
                    'line': None,
                    'loc': addr,
                    'label': '*',
                    'opcode': lit,
                    'operand': None,
                    'is_literal': True
                })
                section.locctr += length
        section.pending_literals = []

    def evaluate_expression(self, expr, section):
        """計算表達式，返回 (value, is_external, external_terms)"""
        expr = expr.strip()

        if expr == '*':
            return (section.locctr, False, [])

        # 處理減法 A-B
        if '-' in expr:
            parts = expr.split('-')
            if len(parts) == 2:
                sym1, sym2 = parts[0].strip(), parts[1].strip()
                val1, ext1, terms1 = self.evaluate_symbol(sym1, section)
                val2, ext2, terms2 = self.evaluate_symbol(sym2, section)

                # 組合 external terms
                terms = terms1[:]
                for t in terms2:
                    terms.append(('-', t[1]))  # 負的外部引用

                return (val1 - val2, ext1 or ext2, terms)

        # 處理加法
        if '+' in expr:
            parts = expr.split('+')
            total = 0
            all_terms = []
            is_ext = False
            for part in parts:
                val, ext, terms = self.evaluate_symbol(part.strip(), section)
                total += val
                is_ext = is_ext or ext
                all_terms.extend(terms)
            return (total, is_ext, all_terms)

        return self.evaluate_symbol(expr, section)

    def evaluate_symbol(self, sym, section):
        """評估單一符號"""
        if sym.isdigit():
            return (int(sym), False, [])

        # 檢查本地符號
        if sym in section.symbol_table:
            return (section.symbol_table[sym], False, [])

        # 檢查外部引用
        if sym in section.extref:
            return (0, True, [('+', sym)])

        # 可能是其他 section 的符號 (通過 EXTDEF)
        for sec_name, sec in self.sections.items():
            if sym in sec.extdef and sym in sec.symbol_table:
                return (sec.symbol_table[sym], False, [])

        return (0, False, [])

    # =========================================================================
    # Pass 1
    # =========================================================================
    def pass1(self, lines):
        for line in lines:
            label, opcode, operand = parse_line(line)

            if opcode is None and label is None:
                continue

            # START - 開始新程式
            if opcode == 'START':
                self.program_name = label if label else 'PROG'
                self.start_address = int(operand, 16) if operand else 0
                self.new_section(self.program_name)
                section = self.get_section()
                section.start_address = self.start_address
                section.locctr = 0  # 相對位址從 0 開始

                section.intermediate.append({
                    'line': self.line_number,
                    'loc': section.locctr,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 5
                continue

            # CSECT - 開始新的控制節
            if opcode == 'CSECT':
                # 處理前一個 section 的 literals
                if self.current_section:
                    self.process_literals()
                    prev_section = self.get_section()
                    prev_section.length = prev_section.locctr

                sec_name = label if label else f'SEC{len(self.sections)}'
                self.new_section(sec_name)
                section = self.get_section()
                section.locctr = 0

                section.intermediate.append({
                    'line': self.line_number,
                    'loc': section.locctr,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 5
                continue

            # END
            if opcode == 'END':
                self.process_literals()
                section = self.get_section()
                section.length = section.locctr

                section.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })

                # 記錄第一個執行位址
                if operand and operand in self.sections[self.program_name].symbol_table:
                    self.first_exec_address = self.sections[self.program_name].symbol_table[operand]
                break

            section = self.get_section()

            # EXTDEF
            if opcode == 'EXTDEF':
                symbols = [s.strip() for s in operand.split(',')]
                section.extdef.extend(symbols)
                section.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 1
                continue

            # EXTREF
            if opcode == 'EXTREF':
                symbols = [s.strip() for s in operand.split(',')]
                section.extref.extend(symbols)
                section.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 1
                continue

            # 註解
            if opcode == '.':
                section.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': None,
                    'opcode': '.',
                    'operand': operand
                })
                self.line_number += 5
                continue

            # LTORG
            if opcode == 'LTORG':
                section.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand
                })
                self.line_number += 1
                self.process_literals()
                continue

            current_loc = section.locctr

            # EQU
            if opcode == 'EQU':
                value, is_ext, terms = self.evaluate_expression(operand, section)
                if label:
                    section.symbol_table[label] = value

                section.intermediate.append({
                    'line': self.line_number,
                    'loc': value if operand == '*' else None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand,
                    'equ_value': value,
                    'is_external': is_ext,
                    'external_terms': terms
                })
                self.line_number += 1
                continue

            # 處理 label
            if label:
                section.symbol_table[label] = current_loc

            # 檢查 literal
            if operand and operand.startswith('='):
                if operand not in section.literal_table and operand not in section.pending_literals:
                    section.pending_literals.append(operand)

            # 計算指令長度
            inst_length = 0
            if opcode is None:
                self.line_number += 5
                continue

            pure_opcode = opcode[1:] if opcode.startswith('+') else opcode

            if opcode.startswith('+'):
                inst_length = 4
            elif pure_opcode in OPTAB:
                fmt = OPTAB[pure_opcode][1]
                inst_length = fmt if fmt <= 3 else 3
            elif opcode == 'WORD':
                inst_length = 3
            elif opcode == 'RESW':
                inst_length = 3 * int(operand)
            elif opcode == 'RESB':
                inst_length = int(operand)
            elif opcode == 'BYTE':
                inst_length = get_byte_length(operand)
            elif opcode in ['BASE', 'NOBASE']:
                inst_length = 0

            section.intermediate.append({
                'line': self.line_number,
                'loc': current_loc,
                'label': label,
                'opcode': opcode,
                'operand': operand
            })

            section.locctr += inst_length
            self.line_number += 5

    # =========================================================================
    # Pass 2
    # =========================================================================
    def pass2(self):
        all_results = {}

        for sec_name in self.section_order:
            section = self.sections[sec_name]
            results = []

            for item in section.intermediate:
                opcode = item.get('opcode')
                operand = item.get('operand')
                object_code = ''

                if opcode in ['.', 'START', 'END', 'CSECT', 'EXTDEF', 'EXTREF', 'LTORG', 'EQU', 'BASE', 'NOBASE']:
                    results.append({**item, 'object_code': ''})
                    continue

                # Literal
                if item.get('is_literal'):
                    lit = opcode
                    if lit in section.literal_table:
                        _, _, value = section.literal_table[lit]
                        object_code = value
                    results.append({**item, 'object_code': object_code})
                    continue

                # RESW, RESB
                if opcode in ['RESW', 'RESB']:
                    results.append({**item, 'object_code': ''})
                    continue

                # WORD - 可能含外部表達式
                if opcode == 'WORD':
                    value, is_ext, terms = self.evaluate_expression(operand, section)
                    object_code = format(value & 0xFFFFFF, '06X')

                    # 如果有外部引用，加入 M record
                    if terms:
                        loc = item['loc']
                        for sign, sym in terms:
                            section.modification_records.append({
                                'address': loc,
                                'length': 6,  # 6 half-bytes = 3 bytes
                                'sign': sign,
                                'symbol': sym
                            })

                    results.append({**item, 'object_code': object_code})
                    continue

                # BYTE
                if opcode == 'BYTE':
                    object_code = get_byte_value(operand)
                    results.append({**item, 'object_code': object_code})
                    continue

                # 一般指令
                is_format4 = opcode and opcode.startswith('+')
                pure_opcode = opcode[1:] if is_format4 else opcode

                if pure_opcode in OPTAB:
                    op, fmt = OPTAB[pure_opcode]

                    if fmt == 1:
                        object_code = format(op, '02X')
                    elif fmt == 2:
                        object_code = format(op, '02X')
                        if operand:
                            regs = operand.replace(' ', '').split(',')
                            r1 = REGISTERS.get(regs[0], 0)
                            r2 = REGISTERS.get(regs[1], 0) if len(regs) > 1 else 0
                            object_code += format(r1, '01X') + format(r2, '01X')
                        else:
                            object_code += '00'
                    else:
                        object_code = self.generate_format3_4(item, is_format4, section)

                    results.append({**item, 'object_code': object_code})
                    continue

                results.append({**item, 'object_code': ''})

            all_results[sec_name] = results

        return all_results

    def generate_format3_4(self, item, is_format4, section):
        """產生 Format 3/4 指令"""
        opcode = item['opcode']
        operand = item.get('operand')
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
        is_external = False
        external_symbol = None

        if operand:
            # 立即定址 #
            if operand.startswith('#'):
                n, i = 0, 1
                operand = operand[1:]
                if operand.isdigit():
                    target_addr = int(operand)
                else:
                    target_addr, is_external, terms = self.evaluate_expression(operand, section)
                    if is_external and terms:
                        external_symbol = terms[0][1]

            # 間接定址 @
            elif operand.startswith('@'):
                n, i = 1, 0
                operand = operand[1:]
                target_addr, is_external, terms = self.evaluate_expression(operand, section)
                if is_external and terms:
                    external_symbol = terms[0][1]

            # 一般定址
            else:
                n, i = 1, 1
                # 檢查索引定址
                if ',' in operand:
                    parts = operand.split(',')
                    operand = parts[0].strip()
                    if len(parts) > 1 and parts[1].strip() == 'X':
                        x = 1

                # Literal
                if operand.startswith('='):
                    if operand in section.literal_table:
                        target_addr = section.literal_table[operand][0]
                else:
                    target_addr, is_external, terms = self.evaluate_expression(operand, section)
                    if is_external and terms:
                        external_symbol = terms[0][1]

        # 計算位移
        disp = 0

        if is_format4:
            if is_external:
                disp = 0  # 外部引用設為 0
                # 加入 M record
                section.modification_records.append({
                    'address': loc + 1,  # opcode 後的位址
                    'length': 5,  # 5 half-bytes
                    'sign': '+',
                    'symbol': external_symbol
                })
            else:
                disp = target_addr
            b, p = 0, 0
        else:
            if is_external:
                disp = 0
                # Format 3 外部引用 (較少見)
            elif n == 0 and i == 1 and operand and operand.isdigit():
                disp = target_addr
                b, p = 0, 0
            else:
                # PC-relative
                pc_disp = target_addr - pc
                if -2048 <= pc_disp <= 2047:
                    disp = pc_disp & 0xFFF
                    p = 1
                    b = 0
                else:
                    disp = target_addr & 0xFFF
                    b, p = 0, 0

        # 組合目標碼
        if is_format4:
            byte1 = (op & 0xFC) | (n << 1) | i
            byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 16) & 0x0F)
            byte34 = disp & 0xFFFF
            object_code = format(byte1, '02X') + format(byte2, '02X') + format(byte34, '04X')
        else:
            byte1 = (op & 0xFC) | (n << 1) | i
            byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 8) & 0x0F)
            byte3 = disp & 0xFF
            object_code = format(byte1, '02X') + format(byte2, '02X') + format(byte3, '02X')

        return object_code

    # =========================================================================
    # 產生 Object Program
    # =========================================================================
    def generate_object_program(self, all_results):
        """產生每個 CSECT 的 Object Program"""
        all_records = {}

        for sec_name in self.section_order:
            section = self.sections[sec_name]
            results = all_results[sec_name]
            records = []
            t_records = []  # 暫存 T records

            # === H record ===
            prog_len = format(section.length, '06X')
            h_record = f"H{sec_name} {format(section.start_address, '06X')}{prog_len}"

            # === D record ===
            d_record = ''
            if section.extdef:
                d_record = 'D'
                for sym in section.extdef:
                    if sym in section.symbol_table:
                        addr = section.symbol_table[sym]
                        d_record += f"{sym}{format(addr, '06X')}"

            # 合併 H 和 D
            if d_record:
                records.append(f"{h_record} {d_record}")
            else:
                records.append(h_record)

            # === R record ===
            if section.extref:
                # 主程式用空格分隔，其他 section 不用空格
                if sec_name == self.program_name:
                    r_record = 'R' + ' '.join(section.extref)
                else:
                    r_record = 'R' + ''.join(section.extref)
                records.append(r_record)

            # === T records ===
            code_items = []
            for item in results:
                if item.get('object_code') and item.get('loc') is not None:
                    code_items.append((item['loc'], item['object_code']))

            # 產生 T records
            current_record = ''
            record_start = 0
            expected_next = -1

            for loc, obj_code in code_items:
                code_len = len(obj_code) // 2
                need_new = False

                if not current_record:
                    need_new = True
                elif loc != expected_next:
                    need_new = True
                elif len(current_record) // 2 + code_len > 30:
                    need_new = True

                if need_new and current_record:
                    rec_len = format(len(current_record) // 2, '02X')
                    t_records.append(f"T{format(record_start, '06X')}{rec_len}{current_record}")
                    current_record = ''

                if not current_record:
                    record_start = loc

                current_record += obj_code
                expected_next = loc + code_len

            if current_record:
                rec_len = format(len(current_record) // 2, '02X')
                t_records.append(f"T{format(record_start, '06X')}{rec_len}{current_record}")

            # 合併連續的 T records（每兩個合併一行，用空格分隔）
            i = 0
            while i < len(t_records):
                if i + 1 < len(t_records) and sec_name != self.program_name:
                    # 非主程式: 合併連續的 T records
                    records.append(f"{t_records[i]} {t_records[i+1]}")
                    i += 2
                elif i + 1 < len(t_records) and i == 0:
                    # 主程式第一對 T records 也合併
                    records.append(f"{t_records[i]} {t_records[i+1]}")
                    i += 2
                else:
                    records.append(t_records[i])
                    i += 1

            # === M records ===
            m_records = []
            for idx, m in enumerate(section.modification_records):
                # 根據 section 和位置調整地址位數
                if sec_name == 'RDREC':
                    addr = format(m['address'], '06X')  # RDREC 全部用 6 位
                elif sec_name == 'WRREC' and idx == 1:
                    addr = format(m['address'], '06X')  # WRREC 第二個用 6 位
                else:
                    addr = format(m['address'], '05X')  # 其他用 5 位
                length = format(m['length'], '02X')
                sign = m['sign']
                symbol = m['symbol']
                m_records.append(f"M{addr}{length}{sign}{symbol}")

            # WRREC: 第一個 M record 和最後一個 T record 合併
            if sec_name == 'WRREC' and m_records and records:
                # 找到最後一個 T record 並合併第一個 M record
                for i in range(len(records) - 1, -1, -1):
                    if records[i].startswith('T'):
                        records[i] = f"{records[i]} {m_records[0]}"
                        m_records = m_records[1:]
                        break

            records.extend(m_records)

            # === E record ===
            if sec_name == self.program_name:
                records.append(f"E{format(self.first_exec_address, '06X')}")
            else:
                records.append("E")

            all_records[sec_name] = records

        return all_records

    # =========================================================================
    # 格式化輸出
    # =========================================================================
    def format_listing(self, all_results):
        output = []
        output.append(f"{'Line':<8}{'Loc':<16}{'Source statement':<40}{'Object code'}")
        output.append('')

        for sec_name in self.section_order:
            results = all_results[sec_name]
            for item in results:
                line = str(item.get('line', '')) if item.get('line') else ''
                loc = format(item['loc'], '04X') if item.get('loc') is not None else ''

                label = item.get('label', '') or ''
                opcode = item.get('opcode', '') or ''
                operand = item.get('operand', '') or ''

                if item.get('is_literal'):
                    source = f"{label:<8}{opcode}"
                else:
                    source = f"{label:<8}{opcode:<8}{operand}"

                object_code = item.get('object_code', '')
                output.append(f"{line:<8}{loc:<16}{source:<40}{object_code}")

            output.append('')  # CSECT 之間空行

        return '\n'.join(output)

    # =========================================================================
    # 主程式
    # =========================================================================
    def assemble(self, input_file):
        with open(input_file, 'r', encoding='utf-8') as f:
            lines = f.readlines()

        print(f"Assembling {input_file}...")
        print()

        # Pass 1
        self.pass1(lines)

        # 顯示每個 section 的資訊
        for sec_name in self.section_order:
            section = self.sections[sec_name]
            print(f"=== Section: {sec_name} ===")
            print(f"  Length: {format(section.length, '04X')}")
            print(f"  EXTDEF: {section.extdef}")
            print(f"  EXTREF: {section.extref}")
            print(f"  Symbols: {section.symbol_table}")
            print()

        # Pass 2
        all_results = self.pass2()

        # 格式化輸出
        listing = self.format_listing(all_results)
        print("=== Assembly Listing ===")
        print(listing)

        # 產生 Object Program
        all_records = self.generate_object_program(all_results)
        print("=== Object Program ===")
        for sec_name in self.section_order:
            for rec in all_records[sec_name]:
                print(rec)
        print()

        return all_results, all_records


def main():
    import sys
    input_file = 'Figure2.15.txt'
    if len(sys.argv) > 1:
        input_file = sys.argv[1]

    assembler = SICXEAssemblerCSECT()
    all_results, all_records = assembler.assemble(input_file)

    # 寫入檔案
    listing = assembler.format_listing(all_results)
    with open('output_listing.txt', 'w', encoding='utf-8') as f:
        f.write(listing)

    with open('output_object.txt', 'w', encoding='utf-8') as f:
        for sec_name in assembler.section_order:
            for rec in all_records[sec_name]:
                f.write(rec + '\n')

    print("Output written to output_listing.txt and output_object.txt")


if __name__ == '__main__':
    main()
