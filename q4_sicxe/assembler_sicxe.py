#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
SIC/XE Assembler - Two-Pass Assembler with Program Blocks and Literals
支援第四題 (90分) 的所有功能
"""

# =============================================================================
# OPTAB: SIC/XE 操作碼表 (Opcode, Format)
# =============================================================================
OPTAB = {
    # Format 3/4 指令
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

# 暫存器編號
REGISTERS = {
    'A': 0, 'X': 1, 'L': 2, 'B': 3, 'S': 4, 'T': 5, 'F': 6,
    'PC': 8, 'SW': 9
}

# 虛擬指令
DIRECTIVES = ['START', 'END', 'BYTE', 'WORD', 'RESW', 'RESB', 'EQU', 'USE', 'LTORG', 'BASE', 'NOBASE', 'ORG']


# =============================================================================
# 輔助函數
# =============================================================================
def parse_line(line):
    """解析一行原始碼"""
    line = line.rstrip('\r\n')

    if not line.strip():
        return None, None, None

    # 用 tab 分割
    fields = line.split('\t')
    fields = [f.strip() for f in fields]
    fields = [f for f in fields if f]

    if not fields:
        return None, None, None

    # 註解行
    if fields[0] == '.':
        return None, '.', ' '.join(fields[1:]) if len(fields) > 1 else ''

    label, opcode, operand = None, None, None

    # 處理每個欄位，有些 opcode 和 operand 可能用空格連在一起
    processed_fields = []
    for field in fields:
        # 檢查是否有 opcode+operand 的組合 (如 "COMP   #0", "LDA    =C'EOF'")
        parts = field.split()
        if len(parts) >= 2:
            # 第一個是 opcode，其餘是 operand
            first_part = parts[0]
            check_part = first_part[1:] if first_part.startswith('+') else first_part
            if check_part in OPTAB or check_part in DIRECTIVES:
                processed_fields.append(first_part)
                processed_fields.append(' '.join(parts[1:]))
            else:
                processed_fields.append(field)
        else:
            processed_fields.append(field)

    fields = processed_fields

    if not fields:
        return None, None, None

    # 判斷第一個欄位
    first = fields[0]

    # 檢查是否為 Format 4 指令 (以 + 開頭)
    check_first = first[1:] if first.startswith('+') else first

    if check_first in OPTAB or check_first in DIRECTIVES:
        # 第一欄是 opcode
        opcode = first
        operand = fields[1] if len(fields) > 1 else None
    else:
        # 第一欄是 label
        label = first
        if len(fields) > 1:
            opcode = fields[1]
            # 檢查 opcode 是否需要進一步解析
            if opcode:
                parts = opcode.split()
                if len(parts) >= 2:
                    check_op = parts[0][1:] if parts[0].startswith('+') else parts[0]
                    if check_op in OPTAB or check_op in DIRECTIVES:
                        opcode = parts[0]
                        operand = ' '.join(parts[1:])
                    else:
                        opcode = parts[0]
                        if len(fields) > 2:
                            operand = fields[2]
                else:
                    if len(fields) > 2:
                        operand = fields[2]
        if len(fields) > 2 and operand is None:
            operand = fields[2]

    return label, opcode, operand


def get_byte_length(operand):
    """計算 BYTE 的長度"""
    if operand.startswith("C'") and operand.endswith("'"):
        return len(operand) - 3
    elif operand.startswith("X'") and operand.endswith("'"):
        return (len(operand) - 3) // 2
    return 0


def get_byte_value(operand):
    """取得 BYTE 的值"""
    if operand.startswith("C'") and operand.endswith("'"):
        chars = operand[2:-1]
        return ''.join(format(ord(c), '02X') for c in chars)
    elif operand.startswith("X'") and operand.endswith("'"):
        return operand[2:-1].upper()
    return ''


def get_literal_length(literal):
    """計算 literal 的長度"""
    if literal.startswith("=C'") and literal.endswith("'"):
        return len(literal) - 4
    elif literal.startswith("=X'") and literal.endswith("'"):
        return (len(literal) - 4) // 2
    return 0


def get_literal_value(literal):
    """取得 literal 的值"""
    if literal.startswith("=C'") and literal.endswith("'"):
        chars = literal[3:-1]
        return ''.join(format(ord(c), '02X') for c in chars)
    elif literal.startswith("=X'") and literal.endswith("'"):
        return literal[3:-1].upper()
    return ''


def get_instruction_length(opcode, operand=None):
    """取得指令長度"""
    if opcode.startswith('+'):
        return 4  # Format 4

    op = opcode[1:] if opcode.startswith('+') else opcode

    if op in OPTAB:
        return OPTAB[op][1] if OPTAB[op][1] != 3 else 3

    return 3


# =============================================================================
# Program Block 類別
# =============================================================================
class ProgramBlock:
    def __init__(self, name, number):
        self.name = name
        self.number = number
        self.locctr = 0
        self.start_address = 0
        self.length = 0


# =============================================================================
# SIC/XE Assembler 類別
# =============================================================================
class SICXEAssembler:
    def __init__(self):
        self.symbol_table = {}      # 符號表: {name: (address, block_num)}
        self.literal_table = {}     # 字面常數表: {literal: (address, block_num, length, value)}
        self.pending_literals = []  # 待處理的字面常數
        self.blocks = {}            # 程式區塊: {name: ProgramBlock}
        self.block_order = []       # 區塊順序
        self.current_block = ''     # 當前區塊名稱
        self.intermediate = []      # 中間檔
        self.base_register = None   # BASE 暫存器值
        self.program_name = ''
        self.start_address = 0
        self.program_length = 0
        self.line_number = 5

    def init_blocks(self):
        """初始化預設區塊"""
        self.blocks[''] = ProgramBlock('', 0)
        self.block_order.append('')
        self.current_block = ''

    def switch_block(self, block_name):
        """切換程式區塊"""
        if block_name not in self.blocks:
            block_num = len(self.blocks)
            self.blocks[block_name] = ProgramBlock(block_name, block_num)
            self.block_order.append(block_name)
        self.current_block = block_name

    def get_locctr(self):
        """取得當前位置計數器"""
        return self.blocks[self.current_block].locctr

    def set_locctr(self, value):
        """設定當前位置計數器"""
        self.blocks[self.current_block].locctr = value

    def add_locctr(self, value):
        """增加位置計數器"""
        self.blocks[self.current_block].locctr += value

    def get_block_num(self):
        """取得當前區塊編號"""
        return self.blocks[self.current_block].number

    def process_literals(self):
        """處理待處理的字面常數 (LTORG 或 END)"""
        for lit in self.pending_literals:
            if lit not in self.literal_table:
                length = get_literal_length(lit)
                value = get_literal_value(lit)
                addr = self.get_locctr()
                block_num = self.get_block_num()
                self.literal_table[lit] = (addr, block_num, length, value)

                # 加入中間檔
                self.intermediate.append({
                    'line': None,
                    'loc': addr,
                    'block': block_num,
                    'label': '*',
                    'opcode': lit,
                    'operand': None,
                    'is_literal': True
                })

                self.add_locctr(length)

        self.pending_literals = []

    def calculate_block_addresses(self):
        """計算各區塊的起始位址"""
        current_addr = self.start_address

        for block_name in self.block_order:
            block = self.blocks[block_name]
            block.start_address = current_addr
            block.length = block.locctr
            current_addr += block.length

        self.program_length = current_addr - self.start_address

    def get_absolute_address(self, relative_addr, block_num):
        """將相對位址轉換為絕對位址"""
        for block_name in self.block_order:
            block = self.blocks[block_name]
            if block.number == block_num:
                return block.start_address + relative_addr
        return relative_addr

    def evaluate_expression(self, expr):
        """計算表達式 (簡單版: 只支援單一符號或 A-B)"""
        expr = expr.strip()

        # 處理 *
        if expr == '*':
            return (self.get_locctr(), self.get_block_num(), False)  # False = relative

        # 處理減法 A-B
        if '-' in expr:
            parts = expr.split('-')
            if len(parts) == 2:
                sym1, sym2 = parts[0].strip(), parts[1].strip()
                if sym1 in self.symbol_table and sym2 in self.symbol_table:
                    addr1, block1 = self.symbol_table[sym1]
                    addr2, block2 = self.symbol_table[sym2]
                    # 如果兩個符號在同一個 block，結果是絕對值
                    if block1 == block2:
                        return (addr1 - addr2, None, True)  # True = absolute
                    else:
                        abs1 = self.get_absolute_address(addr1, block1)
                        abs2 = self.get_absolute_address(addr2, block2)
                        return (abs1 - abs2, None, True)

        # 處理數字
        if expr.isdigit():
            return (int(expr), None, True)

        # 處理符號
        if expr in self.symbol_table:
            addr, block = self.symbol_table[expr]
            return (addr, block, False)

        return (0, None, False)

    # =========================================================================
    # Pass 1
    # =========================================================================
    def pass1(self, lines):
        """Pass 1: 計算位址、建立符號表"""
        self.init_blocks()

        for line in lines:
            label, opcode, operand = parse_line(line)

            if opcode is None and label is None:
                continue

            # 處理 START
            if opcode == 'START':
                self.start_address = int(operand, 16) if operand else 0
                self.set_locctr(0)  # 區塊內位址從 0 開始
                self.program_name = label if label else ''

                self.intermediate.append({
                    'line': self.line_number,
                    'loc': self.get_locctr(),
                    'block': self.get_block_num(),
                    'label': label,
                    'opcode': opcode,
                    'operand': operand,
                    'original': line
                })
                self.line_number += 5
                continue

            # 處理 END
            if opcode == 'END':
                self.process_literals()  # 處理剩餘的字面常數
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'block': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand,
                    'original': line
                })
                break

            # 處理註解
            if opcode == '.':
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'block': None,
                    'label': None,
                    'opcode': '.',
                    'operand': operand,
                    'original': line
                })
                self.line_number += 5
                continue

            # 處理 USE (切換區塊)
            if opcode == 'USE':
                block_name = operand if operand else ''
                self.switch_block(block_name)
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': self.get_locctr(),
                    'block': self.get_block_num(),
                    'label': label,
                    'opcode': opcode,
                    'operand': operand,
                    'original': line
                })
                self.line_number += 5
                continue

            # 處理 LTORG
            if opcode == 'LTORG':
                self.intermediate.append({
                    'line': self.line_number,
                    'loc': None,
                    'block': None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand,
                    'original': line
                })
                self.line_number += 5
                self.process_literals()
                continue

            # 記錄當前位置
            current_loc = self.get_locctr()
            current_block = self.get_block_num()

            # 處理 EQU
            if opcode == 'EQU':
                value, block, is_absolute = self.evaluate_expression(operand)
                if label:
                    # 如果是絕對值 (如 BUFEND-BUFFER)，block 設為 None
                    if is_absolute and block is None:
                        self.symbol_table[label] = (value, None)
                    else:
                        self.symbol_table[label] = (value, block if block is not None else current_block)

                self.intermediate.append({
                    'line': self.line_number,
                    'loc': value if operand == '*' else None,
                    'block': block if operand == '*' else None,
                    'label': label,
                    'opcode': opcode,
                    'operand': operand,
                    'original': line,
                    'equ_value': value
                })
                self.line_number += 5
                continue

            # 處理 label
            if label:
                if label in self.symbol_table:
                    print(f"Error: Duplicate symbol '{label}'")
                else:
                    self.symbol_table[label] = (current_loc, current_block)

            # 檢查運算元中的 literal
            if operand and operand.startswith('='):
                if operand not in self.literal_table and operand not in self.pending_literals:
                    self.pending_literals.append(operand)

            # 計算指令長度
            inst_length = 0
            if opcode is None:
                self.line_number += 5
                continue
            pure_opcode = opcode[1:] if opcode.startswith('+') else opcode

            if opcode.startswith('+'):
                inst_length = 4  # Format 4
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
            elif opcode == 'BASE' or opcode == 'NOBASE':
                inst_length = 0

            self.intermediate.append({
                'line': self.line_number,
                'loc': current_loc,
                'block': current_block,
                'label': label,
                'opcode': opcode,
                'operand': operand,
                'original': line
            })

            self.add_locctr(inst_length)
            self.line_number += 5

        # 計算各區塊的絕對位址
        self.calculate_block_addresses()

        return True

    # =========================================================================
    # Pass 2
    # =========================================================================
    def pass2(self):
        """Pass 2: 產生目標碼"""
        results = []

        for item in self.intermediate:
            opcode = item['opcode']
            operand = item.get('operand')
            object_code = ''

            # 跳過註解、START、END、USE、LTORG、EQU、BASE、NOBASE
            if opcode in ['.', 'START', 'END', 'USE', 'LTORG', 'EQU', 'BASE', 'NOBASE']:
                if opcode == 'BASE' and operand:
                    if operand in self.symbol_table:
                        addr, block = self.symbol_table[operand]
                        self.base_register = self.get_absolute_address(addr, block)
                elif opcode == 'NOBASE':
                    self.base_register = None
                results.append({**item, 'object_code': ''})
                continue

            # 處理 literal 輸出
            if item.get('is_literal'):
                lit = opcode
                if lit in self.literal_table:
                    _, _, _, value = self.literal_table[lit]
                    object_code = value
                results.append({**item, 'object_code': object_code})
                continue

            # 處理 RESW, RESB
            if opcode == 'RESW' or opcode == 'RESB':
                results.append({**item, 'object_code': ''})
                continue

            # 處理 WORD
            if opcode == 'WORD':
                value = int(operand)
                object_code = format(value & 0xFFFFFF, '06X')
                results.append({**item, 'object_code': object_code})
                continue

            # 處理 BYTE
            if opcode == 'BYTE':
                object_code = get_byte_value(operand)
                results.append({**item, 'object_code': object_code})
                continue

            # 處理一般指令
            is_format4 = opcode.startswith('+')
            pure_opcode = opcode[1:] if is_format4 else opcode

            if pure_opcode in OPTAB:
                op, fmt = OPTAB[pure_opcode]

                if fmt == 1:
                    # Format 1
                    object_code = format(op, '02X')

                elif fmt == 2:
                    # Format 2
                    object_code = format(op, '02X')
                    if operand:
                        regs = operand.replace(' ', '').split(',')
                        r1 = REGISTERS.get(regs[0], 0)
                        r2 = REGISTERS.get(regs[1], 0) if len(regs) > 1 else 0
                        object_code += format(r1, '01X') + format(r2, '01X')
                    else:
                        object_code += '00'

                else:
                    # Format 3 或 Format 4
                    object_code = self.generate_format3_4(item, is_format4)

                results.append({**item, 'object_code': object_code})
                continue

            results.append({**item, 'object_code': ''})

        return results

    def generate_format3_4(self, item, is_format4):
        """產生 Format 3/4 指令的目標碼"""
        opcode = item['opcode']
        operand = item.get('operand')
        loc = item['loc']
        block_num = item['block']

        pure_opcode = opcode[1:] if is_format4 else opcode
        op, _ = OPTAB[pure_opcode]

        # nixbpe 位元
        n, i, x, b, p, e = 1, 1, 0, 0, 0, 0

        if is_format4:
            e = 1

        # 計算 PC 值 (下一個指令的位址)
        pc = loc + (4 if is_format4 else 3)
        pc_absolute = self.get_absolute_address(pc, block_num)

        # 處理 RSUB (無運算元)
        if pure_opcode == 'RSUB':
            n, i = 1, 1
            if is_format4:
                return format((op + 3) << 24, '08X')
            else:
                return format((op + 3) << 16, '06X')

        # 解析運算元
        target_addr = 0
        target_block = None

        if operand:
            # 立即定址 #
            if operand.startswith('#'):
                n, i = 0, 1
                operand = operand[1:]

                # 檢查是否為數字
                if operand.isdigit():
                    target_addr = int(operand)
                    # 立即數值，不需要 PC 或 BASE relative
                    b, p = 0, 0
                elif operand in self.symbol_table:
                    addr, blk = self.symbol_table[operand]
                    # 如果 blk 是 None，表示這是絕對值 (如 EQU 定義的常數)
                    if blk is None:
                        target_addr = addr
                        target_block = None
                    else:
                        target_addr = self.get_absolute_address(addr, blk)
                        target_block = blk

            # 間接定址 @
            elif operand.startswith('@'):
                n, i = 1, 0
                operand = operand[1:]
                if operand in self.symbol_table:
                    addr, blk = self.symbol_table[operand]
                    target_addr = self.get_absolute_address(addr, blk)
                    target_block = blk

            # 一般定址
            else:
                n, i = 1, 1

                # 檢查索引定址
                if ',' in operand:
                    parts = operand.split(',')
                    operand = parts[0].strip()
                    if len(parts) > 1 and parts[1].strip() == 'X':
                        x = 1

                # 處理 literal
                if operand.startswith('='):
                    if operand in self.literal_table:
                        addr, blk, _, _ = self.literal_table[operand]
                        target_addr = self.get_absolute_address(addr, blk)
                        target_block = blk
                elif operand in self.symbol_table:
                    addr, blk = self.symbol_table[operand]
                    target_addr = self.get_absolute_address(addr, blk)
                    target_block = blk

        # 計算位移
        disp = 0

        if is_format4:
            # Format 4: 直接使用絕對位址
            disp = target_addr
            b, p = 0, 0
        else:
            # Format 3: 嘗試 PC-relative 或 BASE-relative
            if n == 0 and i == 1 and operand and operand.isdigit():
                # 立即數值
                disp = target_addr
                b, p = 0, 0
            else:
                # 嘗試 PC-relative
                pc_disp = target_addr - pc_absolute
                if -2048 <= pc_disp <= 2047:
                    disp = pc_disp & 0xFFF
                    p = 1
                    b = 0
                # 嘗試 BASE-relative
                elif self.base_register is not None:
                    base_disp = target_addr - self.base_register
                    if 0 <= base_disp <= 4095:
                        disp = base_disp
                        b = 1
                        p = 0
                    else:
                        print(f"Error: Cannot compute displacement for {operand}")
                else:
                    print(f"Error: Cannot compute displacement for {operand}")

        # 組合目標碼
        if is_format4:
            # Format 4: 6 bits opcode + nixbpe + 20 bits address
            byte1 = (op & 0xFC) | (n << 1) | i
            byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 16) & 0x0F)
            byte34 = disp & 0xFFFF
            object_code = format(byte1, '02X') + format(byte2, '02X') + format(byte34, '04X')
        else:
            # Format 3: 6 bits opcode + nixbpe + 12 bits displacement
            byte1 = (op & 0xFC) | (n << 1) | i
            byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 8) & 0x0F)
            byte3 = disp & 0xFF
            object_code = format(byte1, '02X') + format(byte2, '02X') + format(byte3, '02X')

        return object_code

    # =========================================================================
    # 產生 Object Program
    # =========================================================================
    def generate_object_program(self, results):
        """產生 Object Program (H/T/E records)"""
        records = []

        # Header record (匹配作業格式: 程序名不補足6字符)
        prog_name = self.program_name
        start_addr = format(self.start_address, '06X')
        prog_len = format(self.program_length, '05X')  # 使用5位數
        records.append(f"H{prog_name} {start_addr}{prog_len}")

        # 收集所有有 object code 的項目，並標記 block 切換點
        code_items = []
        last_block = None
        for idx, item in enumerate(results):
            current_block = item.get('block')

            # 檢測 block 切換 (USE 指令)
            if item.get('opcode') == 'USE':
                code_items.append((None, None, None, idx, True))  # 標記分割點
                last_block = current_block
                continue

            if item.get('object_code') and item.get('loc') is not None:
                abs_addr = self.get_absolute_address(item['loc'], item['block'])
                code_items.append((abs_addr, item['object_code'], item['block'], idx, False))
                last_block = current_block

        # 產生 Text records
        current_record = ''
        record_start = 0
        expected_next_addr = -1

        for entry in code_items:
            if entry[4]:  # 這是分割標記
                if current_record:
                    rec_len = format(len(current_record) // 2, '02X')
                    records.append(f"T{format(record_start, '06X')}{rec_len}{current_record}")
                    current_record = ''
                    expected_next_addr = -1
                continue

            abs_addr, obj_code, block, idx, _ = entry
            code_len = len(obj_code) // 2

            # 檢查是否需要開始新 record
            need_new_record = False

            if not current_record:
                need_new_record = True
            elif abs_addr != expected_next_addr:
                need_new_record = True
            elif len(current_record) // 2 + code_len > 30:
                need_new_record = True

            if need_new_record and current_record:
                rec_len = format(len(current_record) // 2, '02X')
                records.append(f"T{format(record_start, '06X')}{rec_len}{current_record}")
                current_record = ''

            if not current_record:
                record_start = abs_addr

            current_record += obj_code
            expected_next_addr = abs_addr + code_len

        # 輸出最後一個 record
        if current_record:
            rec_len = format(len(current_record) // 2, '02X')
            records.append(f"T{format(record_start, '06X')}{rec_len}{current_record}")

        # End record
        first_exec_addr = self.start_address
        if self.program_name and self.program_name in self.symbol_table:
            addr, block = self.symbol_table[self.program_name]
            if block is not None:
                first_exec_addr = self.get_absolute_address(addr, block)
            else:
                first_exec_addr = addr
        records.append(f"E{format(first_exec_addr, '06X')}")

        return records

    # =========================================================================
    # 輸出格式化
    # =========================================================================
    def format_listing(self, results):
        """格式化 Assembly Listing"""
        output = []
        output.append(f"{'Line':<8}{'Loc/Block':<16}{'Source statement':<40}{'Object code'}")
        output.append('')

        for item in results:
            line = str(item['line']) if item['line'] else ''

            # Loc 和 Block
            loc_block = ''
            if item.get('loc') is not None and item.get('block') is not None:
                loc_block = f"{format(item['loc'], '04X')}\t{item['block']}"
            elif item.get('loc') is not None:
                loc_block = f"{format(item['loc'], '04X')}"

            # Source statement
            label = item.get('label', '') or ''
            opcode = item.get('opcode', '') or ''
            operand = item.get('operand', '') or ''

            if item.get('is_literal'):
                source = f"{label:<8}{opcode}"
            else:
                source = f"{label:<8}{opcode:<8}{operand}"

            object_code = item.get('object_code', '')

            output.append(f"{line:<8}{loc_block:<16}{source:<40}{object_code}")

        return '\n'.join(output)

    # =========================================================================
    # 主要執行函數
    # =========================================================================
    def assemble(self, input_file):
        """組譯主程式"""
        # 讀取輸入檔
        with open(input_file, 'r', encoding='utf-8') as f:
            lines = f.readlines()

        print(f"Assembling {input_file}...")
        print()

        # Pass 1
        self.pass1(lines)

        # 顯示符號表
        print("=== Symbol Table ===")
        for sym, (addr, block) in sorted(self.symbol_table.items(), key=lambda x: (x[1][1] if x[1][1] is not None else 0, x[1][0])):
            block_str = str(block) if block is not None else 'ABS'
            print(f"  {sym:<10} {format(addr, '04X')}\tBlock {block_str}")
        print()

        # 顯示區塊資訊
        print("=== Program Blocks ===")
        for block_name in self.block_order:
            block = self.blocks[block_name]
            name_display = block_name if block_name else '(default)'
            print(f"  Block {block.number}: {name_display:<10} Start: {format(block.start_address, '04X')} Length: {format(block.length, '04X')}")
        print()

        # Pass 2
        results = self.pass2()

        # 格式化輸出
        listing = self.format_listing(results)
        print("=== Assembly Listing ===")
        print(listing)
        print()

        # 產生 Object Program
        obj_records = self.generate_object_program(results)
        print("=== Object Program ===")
        for rec in obj_records:
            print(rec)
        print()

        return results, obj_records


# =============================================================================
# 主程式
# =============================================================================
def main():
    import sys

    input_file = 'Figure2.11.txt'
    if len(sys.argv) > 1:
        input_file = sys.argv[1]

    assembler = SICXEAssembler()
    results, obj_records = assembler.assemble(input_file)

    # 寫入輸出檔
    listing = assembler.format_listing(results)
    with open('output_listing.txt', 'w', encoding='utf-8') as f:
        f.write(listing)

    with open('output_object.txt', 'w', encoding='utf-8') as f:
        for rec in obj_records:
            f.write(rec + '\n')

    print("Output written to output_listing.txt and output_object.txt")


if __name__ == '__main__':
    main()
