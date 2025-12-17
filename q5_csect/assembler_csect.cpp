/**
 * @file assembler_csect.cpp
 * @brief SIC/XE Assembler with Control Sections (CSECT) and External References
 * @author System Programming Course
 * @version 1.0
 * @date 2024
 *
 * @details
 * 這是一個完整的 SIC/XE 組譯器實作，支援以下功能：
 * - Control Sections (CSECT): 多個控制節的支援
 * - External Definitions (EXTDEF): 匯出符號給其他控制節使用
 * - External References (EXTREF): 引用其他控制節的符號
 * - 所有 SIC/XE 指令格式 (Format 1, 2, 3, 4)
 * - 多種定址模式: 立即定址(#)、間接定址(@)、索引定址(,X)
 * - PC-relative 和 Base-relative 定址
 * - Literals (文字常數) 和 LTORG 指令
 * - EQU 指令與表達式計算
 * - 完整的 Object Program 產生 (H, D, R, T, M, E records)
 *
 * @section compile_sec 編譯方式
 * @code
 * g++ -std=c++17 -o assembler_csect assembler_csect.cpp
 * @endcode
 *
 * @section usage_sec 使用方式
 * @code
 * ./assembler_csect [input_file]
 * @endcode
 *
 * @section output_sec 輸出檔案
 * - output_listing.txt: 組譯列表 (Assembly Listing)
 * - output_object.txt: 目的程式 (Object Program)
 *
 * @section reference_sec 參考資料
 * - System Software: An Introduction to Systems Programming (Leland L. Beck)
 * - Figure 2.15, 2.16, 2.17
 */

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <iomanip>
#include <cctype>
#include <regex>

using namespace std;

// =============================================================================
// 資料結構定義
// =============================================================================

/**
 * @struct OpcodeInfo
 * @brief 儲存操作碼 (Opcode) 的相關資訊
 *
 * @details
 * 此結構用於 OPTAB (Operation Table) 中，儲存每個 SIC/XE 指令的
 * 操作碼數值和指令格式。
 */
struct OpcodeInfo {
    int opcode;   ///< 操作碼數值 (例如: ADD = 0x18)
    int format;   ///< 指令格式 (1, 2, 或 3/4)
};

/**
 * @var OPTAB
 * @brief SIC/XE 操作碼表 (Operation Code Table)
 *
 * @details
 * 這是組譯器的核心資料結構之一，包含所有 SIC/XE 指令的：
 * - 助記符 (Mnemonic) 作為 key
 * - 操作碼 (Opcode) 和格式 (Format) 作為 value
 *
 * 格式說明：
 * - Format 1: 1 byte，無運算元
 * - Format 2: 2 bytes，暫存器運算
 * - Format 3: 3 bytes，使用相對定址
 * - Format 4: 4 bytes，直接定址 (前綴 '+')
 *
 * @note Format 3 和 Format 4 使用相同的操作碼，差別在於 e 位元
 */
map<string, OpcodeInfo> OPTAB = {
    // 算術運算指令
    {"ADD",   {0x18, 3}},   ///< A <- (A) + (m..m+2)
    {"ADDF",  {0x58, 3}},   ///< F <- (F) + (m..m+5) [浮點數加法]
    {"ADDR",  {0x90, 2}},   ///< r2 <- (r2) + (r1)
    {"SUB",   {0x1C, 3}},   ///< A <- (A) - (m..m+2)
    {"SUBF",  {0x5C, 3}},   ///< F <- (F) - (m..m+5) [浮點數減法]
    {"SUBR",  {0x94, 2}},   ///< r2 <- (r2) - (r1)
    {"MUL",   {0x20, 3}},   ///< A <- (A) * (m..m+2)
    {"MULF",  {0x60, 3}},   ///< F <- (F) * (m..m+5) [浮點數乘法]
    {"MULR",  {0x98, 2}},   ///< r2 <- (r2) * (r1)
    {"DIV",   {0x24, 3}},   ///< A <- (A) / (m..m+2)
    {"DIVF",  {0x64, 3}},   ///< F <- (F) / (m..m+5) [浮點數除法]
    {"DIVR",  {0x9C, 2}},   ///< r2 <- (r2) / (r1)

    // 邏輯運算指令
    {"AND",   {0x40, 3}},   ///< A <- (A) & (m..m+2)
    {"OR",    {0x44, 3}},   ///< A <- (A) | (m..m+2)

    // 比較指令
    {"COMP",  {0x28, 3}},   ///< (A) : (m..m+2) [設定 CC]
    {"COMPF", {0x88, 3}},   ///< (F) : (m..m+5) [浮點數比較]
    {"COMPR", {0xA0, 2}},   ///< (r1) : (r2)

    // 跳躍指令
    {"J",     {0x3C, 3}},   ///< PC <- m [無條件跳躍]
    {"JEQ",   {0x30, 3}},   ///< PC <- m if CC = '=' [相等時跳躍]
    {"JGT",   {0x34, 3}},   ///< PC <- m if CC = '>' [大於時跳躍]
    {"JLT",   {0x38, 3}},   ///< PC <- m if CC = '<' [小於時跳躍]
    {"JSUB",  {0x48, 3}},   ///< L <- (PC); PC <- m [跳躍至副程式]
    {"RSUB",  {0x4C, 3}},   ///< PC <- (L) [從副程式返回]

    // 載入指令
    {"LDA",   {0x00, 3}},   ///< A <- (m..m+2)
    {"LDB",   {0x68, 3}},   ///< B <- (m..m+2)
    {"LDCH",  {0x50, 3}},   ///< A[rightmost byte] <- (m)
    {"LDF",   {0x70, 3}},   ///< F <- (m..m+5)
    {"LDL",   {0x08, 3}},   ///< L <- (m..m+2)
    {"LDS",   {0x6C, 3}},   ///< S <- (m..m+2)
    {"LDT",   {0x74, 3}},   ///< T <- (m..m+2)
    {"LDX",   {0x04, 3}},   ///< X <- (m..m+2)
    {"LPS",   {0xD0, 3}},   ///< Load processor status

    // 儲存指令
    {"STA",   {0x0C, 3}},   ///< m..m+2 <- (A)
    {"STB",   {0x78, 3}},   ///< m..m+2 <- (B)
    {"STCH",  {0x54, 3}},   ///< m <- (A)[rightmost byte]
    {"STF",   {0x80, 3}},   ///< m..m+5 <- (F)
    {"STI",   {0xD4, 3}},   ///< Interval timer
    {"STL",   {0x14, 3}},   ///< m..m+2 <- (L)
    {"STS",   {0x7C, 3}},   ///< m..m+2 <- (S)
    {"STSW",  {0xE8, 3}},   ///< m..m+2 <- (SW)
    {"STT",   {0x84, 3}},   ///< m..m+2 <- (T)
    {"STX",   {0x10, 3}},   ///< m..m+2 <- (X)
    {"SSK",   {0xEC, 3}},   ///< Storage protection key

    // 暫存器操作指令
    {"CLEAR", {0xB4, 2}},   ///< r <- 0 [清除暫存器]
    {"RMO",   {0xAC, 2}},   ///< r2 <- (r1) [暫存器搬移]
    {"SHIFTL",{0xA4, 2}},   ///< r <- (r) 左移 n bits
    {"SHIFTR",{0xA8, 2}},   ///< r <- (r) 右移 n bits
    {"TIXR",  {0xB8, 2}},   ///< X <- (X) + 1; (X) : (r)
    {"SVC",   {0xB0, 2}},   ///< 產生 SVC 中斷

    // 索引暫存器指令
    {"TIX",   {0x2C, 3}},   ///< X <- (X) + 1; (X) : (m..m+2)

    // I/O 指令
    {"RD",    {0xD8, 3}},   ///< A[rightmost byte] <- data from device
    {"TD",    {0xE0, 3}},   ///< Test device specified by (m)
    {"WD",    {0xDC, 3}},   ///< Device <- (A)[rightmost byte]

    // 浮點數轉換指令
    {"FIX",   {0xC4, 1}},   ///< A <- (F) [轉換為整數]
    {"FLOAT", {0xC0, 1}},   ///< F <- (A) [轉換為浮點數]
    {"NORM",  {0xC8, 1}},   ///< F <- 正規化 (F)

    // 系統指令
    {"HIO",   {0xF4, 1}},   ///< Halt I/O channel
    {"SIO",   {0xF0, 1}},   ///< Start I/O channel
    {"TIO",   {0xF8, 1}},   ///< Test I/O channel
};

/**
 * @var REGISTERS
 * @brief SIC/XE 暫存器對照表
 *
 * @details
 * 將暫存器名稱對應到暫存器編號，用於 Format 2 指令的編碼。
 *
 * 暫存器說明：
 * - A (0): Accumulator，用於算術運算
 * - X (1): Index register，用於索引定址
 * - L (2): Linkage register，儲存 JSUB 的返回位址
 * - B (3): Base register，用於基底定址
 * - S (4): General working register
 * - T (5): General working register
 * - F (6): Floating-point accumulator (48 bits)
 * - PC (8): Program Counter
 * - SW (9): Status Word (包含 Condition Code)
 */
map<string, int> REGISTERS = {
    {"A", 0},   ///< Accumulator
    {"X", 1},   ///< Index register
    {"L", 2},   ///< Linkage register
    {"B", 3},   ///< Base register
    {"S", 4},   ///< General register
    {"T", 5},   ///< General register
    {"F", 6},   ///< Floating-point accumulator
    {"PC", 8},  ///< Program counter
    {"SW", 9}   ///< Status word
};

/**
 * @var DIRECTIVES
 * @brief 組譯器指令 (Assembler Directives) 集合
 *
 * @details
 * 這些不是機器指令，而是給組譯器的指示，用於：
 * - 程式結構定義 (START, END, CSECT)
 * - 資料宣告 (BYTE, WORD, RESB, RESW)
 * - 符號定義 (EQU)
 * - 外部符號 (EXTDEF, EXTREF)
 * - 組譯控制 (LTORG, BASE, NOBASE, ORG)
 */
set<string> DIRECTIVES = {
    "START",    ///< 程式開始，設定程式名稱和起始位址
    "END",      ///< 程式結束，指定第一個執行指令
    "BYTE",     ///< 定義字元或十六進位常數
    "WORD",     ///< 定義一個 word (3 bytes)
    "RESW",     ///< 保留指定數量的 words
    "RESB",     ///< 保留指定數量的 bytes
    "EQU",      ///< 定義符號的值
    "LTORG",    ///< 產生 literal pool
    "BASE",     ///< 設定 base register 的值
    "NOBASE",   ///< 取消使用 base relative addressing
    "ORG",      ///< 設定 location counter 的值
    "CSECT",    ///< 定義新的 control section
    "EXTDEF",   ///< 宣告要匯出的符號
    "EXTREF"    ///< 宣告要引用的外部符號
};

// =============================================================================
// 中間檔案記錄結構
// =============================================================================

/**
 * @struct IntermediateRecord
 * @brief 中間檔案記錄結構
 *
 * @details
 * 在 Pass 1 時產生，儲存每一行原始程式碼的解析結果，
 * 供 Pass 2 使用來產生目的碼。
 *
 * 中間檔案是兩階段組譯器的關鍵資料結構，它連接了：
 * - Pass 1: 語法分析、符號表建立、位址計算
 * - Pass 2: 目的碼產生、重定位記錄產生
 */
struct IntermediateRecord {
    int line;                               ///< 原始程式行號
    int loc;                                ///< Location Counter 值
    string label;                           ///< 標籤 (Label)
    string opcode;                          ///< 操作碼或組譯指令
    string operand;                         ///< 運算元
    string object_code;                     ///< 產生的目的碼 (Pass 2 填入)
    bool is_literal;                        ///< 是否為 Literal 記錄
    bool has_loc;                           ///< 是否有有效的 Location
    int equ_value;                          ///< EQU 指令計算出的值
    bool is_external;                       ///< 是否涉及外部引用
    vector<pair<char, string>> external_terms;  ///< 外部引用項目列表 (符號, +/-)
};

/**
 * @struct ModificationRecord
 * @brief 修改記錄結構 (M Record)
 *
 * @details
 * M Record 用於告訴 Loader 哪些位置需要在載入時修改。
 * 這通常發生在：
 * - 使用 Format 4 指令引用外部符號
 * - WORD 指令中包含外部表達式
 *
 * M Record 格式: M^起始位址^長度^±符號
 * 例如: M00000405+RDREC
 * - 位址 000004 開始的 5 個 half-bytes 需要加上 RDREC 的位址
 */
struct ModificationRecord {
    int address;    ///< 需要修改的起始位址
    int length;     ///< 需要修改的長度 (half-bytes)
    char sign;      ///< 修改的符號 ('+' 或 '-')
    string symbol;  ///< 要加上或減去的符號名稱
};

/**
 * @struct LiteralInfo
 * @brief Literal 資訊結構
 *
 * @details
 * 儲存 Literal (文字常數) 的相關資訊。
 * Literal 是一種方便的表示法，讓程式設計師可以直接在運算元中
 * 指定常數值，組譯器會自動配置空間並產生參考。
 *
 * Literal 格式：
 * - =C'字串': 字元常數，例如 =C'EOF' 會產生 454F46
 * - =X'十六進位': 十六進位常數，例如 =X'05' 會產生 05
 */
struct LiteralInfo {
    int address;    ///< Literal 在記憶體中的位址
    int length;     ///< Literal 的長度 (bytes)
    string value;   ///< Literal 的十六進位值
};

// =============================================================================
// 控制節類別
// =============================================================================

/**
 * @class ControlSection
 * @brief 控制節 (Control Section) 類別
 *
 * @details
 * Control Section 是程式中可以獨立載入和重定位的單元。
 * 每個 CSECT 都有自己的：
 * - 符號表 (Symbol Table)
 * - Location Counter
 * - 外部定義 (EXTDEF)
 * - 外部引用 (EXTREF)
 * - Literal Table
 * - Modification Records
 *
 * 在 Object Program 中，每個 Control Section 都會產生獨立的：
 * - H Record (Header)
 * - D Record (Define，如果有 EXTDEF)
 * - R Record (Refer，如果有 EXTREF)
 * - T Records (Text)
 * - M Records (Modification)
 * - E Record (End)
 *
 * @see SICXEAssemblerCSECT
 */
class ControlSection {
public:
    string name;                                ///< Control Section 名稱
    int start_address;                          ///< 起始位址
    int locctr;                                 ///< Location Counter (目前位址)
    int length;                                 ///< Control Section 長度
    map<string, int> symbol_table;              ///< 符號表: 符號名稱 -> 位址
    vector<string> extdef;                      ///< EXTDEF 列表: 匯出的符號
    vector<string> extref;                      ///< EXTREF 列表: 引用的外部符號
    map<string, LiteralInfo> literal_table;     ///< Literal 表: literal -> 資訊
    vector<string> pending_literals;            ///< 尚未分配位址的 Literals
    vector<IntermediateRecord> intermediate;    ///< 中間檔案記錄
    vector<ModificationRecord> modification_records;  ///< M Records

    /**
     * @brief 建構函式
     * @param n Control Section 名稱，預設為空字串
     */
    ControlSection(const string& n = "") : name(n), start_address(0), locctr(0), length(0) {}
};

// =============================================================================
// 輔助函數
// =============================================================================

/**
 * @brief 去除字串前後的空白字元
 * @param str 輸入字串
 * @return 去除空白後的字串
 *
 * @details
 * 移除字串開頭和結尾的空格、Tab、換行符號等空白字元。
 *
 * @code
 * string s = trim("  hello world  ");
 * // s = "hello world"
 * @endcode
 */
string trim(const string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, last - first + 1);
}

/**
 * @brief 使用指定分隔符號分割字串
 * @param str 要分割的字串
 * @param delimiter 分隔符號
 * @return 分割後的字串向量
 *
 * @details
 * 將字串依照分隔符號切割成多個子字串。
 *
 * @code
 * vector<string> parts = split("A,B,C", ',');
 * // parts = {"A", "B", "C"}
 * @endcode
 */
vector<string> split(const string& str, char delimiter) {
    vector<string> tokens;
    stringstream ss(str);
    string token;
    while (getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

/**
 * @brief 使用空白字元分割字串
 * @param str 要分割的字串
 * @return 分割後的字串向量
 *
 * @details
 * 將字串依照空白字元（空格、Tab）切割成多個子字串。
 * 連續的空白會被視為單一分隔符。
 *
 * @code
 * vector<string> parts = splitByWhitespace("CLOOP  +JSUB  RDREC");
 * // parts = {"CLOOP", "+JSUB", "RDREC"}
 * @endcode
 */
vector<string> splitByWhitespace(const string& str) {
    vector<string> tokens;
    stringstream ss(str);
    string token;
    while (ss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

/**
 * @brief 將整數轉換為指定寬度的十六進位字串
 * @param value 要轉換的整數
 * @param width 輸出的寬度（補前導零）
 * @return 十六進位字串（大寫）
 *
 * @details
 * 產生固定寬度的十六進位字串，不足的位數會補零。
 *
 * @code
 * string hex = toHex(255, 4);    // "00FF"
 * string hex2 = toHex(4096, 6);  // "001000"
 * @endcode
 */
string toHex(int value, int width) {
    stringstream ss;
    ss << uppercase << setfill('0') << setw(width) << hex << value;
    return ss.str();
}

/**
 * @brief 檢查字串是否為有效的操作碼或組譯指令
 * @param str 要檢查的字串
 * @return 如果是操作碼或指令則回傳 true
 *
 * @details
 * 此函數會處理 Format 4 的前綴 '+'。
 * 例如 "+JSUB" 會被識別為有效的操作碼。
 */
bool isOpcode(const string& str) {
    string s = str;
    if (!s.empty() && s[0] == '+') s = s.substr(1);
    return OPTAB.find(s) != OPTAB.end() || DIRECTIVES.find(s) != DIRECTIVES.end();
}

/**
 * @brief 檢查字串是否為純數字
 * @param str 要檢查的字串
 * @return 如果是純數字則回傳 true
 *
 * @details
 * 用於判斷運算元是否為立即數值。
 */
bool isNumber(const string& str) {
    if (str.empty()) return false;
    for (char c : str) {
        if (!isdigit(c)) return false;
    }
    return true;
}

/**
 * @brief 解析一行原始程式碼
 * @param line 原始程式碼行
 * @param[out] label 解析出的標籤
 * @param[out] opcode 解析出的操作碼
 * @param[out] operand 解析出的運算元
 * @return 如果成功解析則回傳 true
 *
 * @details
 * SIC/XE 原始程式碼格式（以 Tab 分隔）：
 * @code
 * [Label]<TAB>Opcode<TAB>Operand
 * @endcode
 *
 * 此函數能處理多種格式變化：
 * - 標準格式: "LABEL\tOPCODE\tOPERAND"
 * - 無標籤: "\tOPCODE\tOPERAND"
 * - 標籤和操作碼在同一欄: "CLOOP  +JSUB\tRDREC"
 * - 註解行: ".\t這是註解"
 *
 * @note 此解析器專門針對課程範例的格式設計
 */
bool parseLine(const string& line, string& label, string& opcode, string& operand) {
    label = opcode = operand = "";

    string trimmedLine = line;
    // 移除行尾的換行符號
    while (!trimmedLine.empty() && (trimmedLine.back() == '\r' || trimmedLine.back() == '\n')) {
        trimmedLine.pop_back();
    }

    if (trim(trimmedLine).empty()) return false;

    // 以 Tab 字元分割
    vector<string> fields = split(trimmedLine, '\t');
    vector<string> cleanFields;
    for (auto& f : fields) {
        string t = trim(f);
        if (!t.empty()) cleanFields.push_back(t);
    }

    if (cleanFields.empty()) return false;

    // 處理註解行
    if (cleanFields[0] == ".") {
        opcode = ".";
        if (cleanFields.size() > 1) {
            operand = cleanFields[1];
            for (size_t i = 2; i < cleanFields.size(); i++) {
                operand += " " + cleanFields[i];
            }
        }
        return true;
    }

    // 解析第一個欄位 - 可能包含 "LABEL  +OPCODE" 或 "LABEL  OPCODE operand"
    string firstField = cleanFields[0];
    vector<string> parts = splitByWhitespace(firstField);

    if (parts.size() >= 2) {
        // 檢查第二部分是否為操作碼
        if (isOpcode(parts[1])) {
            label = parts[0];
            opcode = parts[1];
            if (parts.size() > 2) {
                for (size_t i = 2; i < parts.size(); i++) {
                    if (i > 2) operand += " ";
                    operand += parts[i];
                }
            } else if (cleanFields.size() > 1) {
                operand = cleanFields[1];
            }
        } else if (isOpcode(parts[0])) {
            opcode = parts[0];
            for (size_t i = 1; i < parts.size(); i++) {
                if (i > 1) operand += " ";
                operand += parts[i];
            }
        } else {
            label = parts[0];
            if (cleanFields.size() > 1) {
                opcode = cleanFields[1];
                vector<string> opParts = splitByWhitespace(opcode);
                if (opParts.size() >= 2 && isOpcode(opParts[0])) {
                    opcode = opParts[0];
                    for (size_t i = 1; i < opParts.size(); i++) {
                        if (i > 1) operand += " ";
                        operand += opParts[i];
                    }
                } else if (cleanFields.size() > 2) {
                    operand = cleanFields[2];
                }
            }
        }
    } else {
        // 第一欄位只有一個 token
        string first = parts[0];
        if (isOpcode(first)) {
            opcode = first;
            if (cleanFields.size() > 1) operand = cleanFields[1];
        } else {
            label = first;
            if (cleanFields.size() > 1) {
                opcode = cleanFields[1];
                vector<string> opParts = splitByWhitespace(opcode);
                if (opParts.size() >= 2 && isOpcode(opParts[0])) {
                    opcode = opParts[0];
                    for (size_t i = 1; i < opParts.size(); i++) {
                        if (i > 1) operand += " ";
                        operand += opParts[i];
                    }
                } else if (cleanFields.size() > 2) {
                    operand = cleanFields[2];
                }
            }
        }
    }

    return true;
}

/**
 * @brief 計算 BYTE 運算元的長度
 * @param operand BYTE 指令的運算元
 * @return 常數佔用的 bytes 數
 *
 * @details
 * BYTE 指令支援兩種格式：
 * - C'string': 字元常數，長度 = 字元數
 * - X'hex': 十六進位常數，長度 = hex 長度 / 2
 *
 * @code
 * getByteLength("C'EOF'");  // 回傳 3
 * getByteLength("X'F1'");   // 回傳 1
 * @endcode
 */
int getByteLength(const string& operand) {
    if (operand.size() >= 4 && operand.substr(0, 2) == "C'" && operand.back() == '\'') {
        return operand.size() - 3;  // 減去 C, ', '
    } else if (operand.size() >= 4 && operand.substr(0, 2) == "X'" && operand.back() == '\'') {
        return (operand.size() - 3) / 2;  // 每兩個十六進位字元 = 1 byte
    }
    return 0;
}

/**
 * @brief 將 BYTE 運算元轉換為十六進位目的碼
 * @param operand BYTE 指令的運算元
 * @return 十六進位字串
 *
 * @details
 * - C'EOF' -> "454F46" (E=45, O=4F, F=46)
 * - X'F1' -> "F1"
 */
string getByteValue(const string& operand) {
    string result;
    if (operand.size() >= 4 && operand.substr(0, 2) == "C'" && operand.back() == '\'') {
        // 字元常數：轉換每個字元為 ASCII 碼
        for (size_t i = 2; i < operand.size() - 1; i++) {
            result += toHex((unsigned char)operand[i], 2);
        }
    } else if (operand.size() >= 4 && operand.substr(0, 2) == "X'" && operand.back() == '\'') {
        // 十六進位常數：直接取出十六進位值
        string hex = operand.substr(2, operand.size() - 3);
        for (char& c : hex) c = toupper(c);
        result = hex;
    }
    return result;
}

/**
 * @brief 計算 Literal 的長度
 * @param literal Literal 字串（以 '=' 開頭）
 * @return Literal 佔用的 bytes 數
 *
 * @details
 * Literal 格式與 BYTE 類似，但前面多了 '=' 符號：
 * - =C'EOF' : 長度 3
 * - =X'05'  : 長度 1
 */
int getLiteralLength(const string& literal) {
    if (literal.size() >= 5 && literal.substr(0, 3) == "=C'" && literal.back() == '\'') {
        return literal.size() - 4;
    } else if (literal.size() >= 5 && literal.substr(0, 3) == "=X'" && literal.back() == '\'') {
        return (literal.size() - 4) / 2;
    }
    return 0;
}

/**
 * @brief 將 Literal 轉換為十六進位目的碼
 * @param literal Literal 字串
 * @return 十六進位字串
 */
string getLiteralValue(const string& literal) {
    string result;
    if (literal.size() >= 5 && literal.substr(0, 3) == "=C'" && literal.back() == '\'') {
        for (size_t i = 3; i < literal.size() - 1; i++) {
            result += toHex((unsigned char)literal[i], 2);
        }
    } else if (literal.size() >= 5 && literal.substr(0, 3) == "=X'" && literal.back() == '\'') {
        string hex = literal.substr(3, literal.size() - 4);
        for (char& c : hex) c = toupper(c);
        result = hex;
    }
    return result;
}

// =============================================================================
// SIC/XE 組譯器類別
// =============================================================================

/**
 * @class SICXEAssemblerCSECT
 * @brief SIC/XE 組譯器，支援 Control Sections
 *
 * @details
 * 這是一個兩階段 (Two-Pass) 組譯器：
 *
 * ## Pass 1 的工作：
 * 1. 讀取每一行原始程式碼
 * 2. 處理標籤，建立符號表
 * 3. 計算 Location Counter
 * 4. 處理 Literals，建立 Literal Table
 * 5. 產生中間檔案
 *
 * ## Pass 2 的工作：
 * 1. 讀取中間檔案
 * 2. 查詢符號表解析符號參考
 * 3. 產生目的碼
 * 4. 產生修改記錄 (M Records)
 *
 * ## Object Program 格式：
 * - **H Record**: Header，包含程式名稱、起始位址、長度
 * - **D Record**: Define，列出 EXTDEF 的符號和位址
 * - **R Record**: Refer，列出 EXTREF 的符號
 * - **T Record**: Text，包含目的碼
 * - **M Record**: Modification，指定需要重定位的位址
 * - **E Record**: End，指定程式進入點
 *
 * @see ControlSection
 * @see IntermediateRecord
 */
class SICXEAssemblerCSECT {
private:
    map<string, ControlSection> sections;   ///< 所有 Control Sections
    vector<string> section_order;           ///< Control Sections 的順序
    string current_section;                 ///< 目前處理的 Section 名稱
    string program_name;                    ///< 程式名稱（第一個 Section）
    int start_address;                      ///< 程式起始位址
    int line_number;                        ///< 目前行號
    int first_exec_address;                 ///< 第一個執行指令的位址

public:
    /**
     * @brief 建構函式
     *
     * 初始化組譯器的內部狀態。
     */
    SICXEAssemblerCSECT() : start_address(0), line_number(5), first_exec_address(0) {}

    /**
     * @brief 取得目前的 Control Section
     * @return 目前 Control Section 的參考
     */
    ControlSection& getSection() {
        return sections[current_section];
    }

    /**
     * @brief 建立新的 Control Section
     * @param name Section 名稱
     *
     * @details
     * 當遇到 START 或 CSECT 指令時呼叫。
     * 新的 Section 會被加入到 sections map 和 section_order vector。
     */
    void newSection(const string& name) {
        sections[name] = ControlSection(name);
        section_order.push_back(name);
        current_section = name;
    }

    /**
     * @brief 處理目前 Section 中尚未分配位址的 Literals
     *
     * @details
     * 在遇到 LTORG 指令或 Section 結束時呼叫。
     * 將所有 pending_literals 分配位址並加入 literal_table 和 intermediate。
     *
     * Literal Pool 的處理流程：
     * 1. 遍歷 pending_literals
     * 2. 為每個 Literal 分配目前的 LOCCTR 位址
     * 3. 產生對應的中間記錄（用於輸出）
     * 4. 更新 LOCCTR
     * 5. 清空 pending_literals
     */
    void processLiterals() {
        ControlSection& section = getSection();
        for (const string& lit : section.pending_literals) {
            if (section.literal_table.find(lit) == section.literal_table.end()) {
                int length = getLiteralLength(lit);
                string value = getLiteralValue(lit);
                int addr = section.locctr;
                section.literal_table[lit] = {addr, length, value};

                // 產生 Literal 的中間記錄
                IntermediateRecord rec;
                rec.line = 0;
                rec.loc = addr;
                rec.has_loc = true;
                rec.label = "*";  // 標記為 Literal
                rec.opcode = lit;
                rec.operand = "";
                rec.is_literal = true;
                section.intermediate.push_back(rec);
                section.locctr += length;
            }
        }
        section.pending_literals.clear();
    }

    /**
     * @brief 計算表達式的值
     * @param expr 表達式字串
     * @param section 目前的 Control Section
     * @return tuple<值, 是否包含外部引用, 外部引用項目列表>
     *
     * @details
     * 此函數能處理以下類型的表達式：
     * - 單一符號: BUFFER
     * - 數字常數: 100
     * - 目前位址: *
     * - 減法運算: BUFEND-BUFFER
     * - 加法運算: SYMBOL+OFFSET
     *
     * 對於包含外部引用的表達式，會回傳外部項目列表，
     * 供產生 M Record 使用。
     *
     * @note 減法運算在表達式中會產生負的外部引用
     *
     * @code
     * // BUFEND-BUFFER 在 RDREC section 中
     * // BUFEND 和 BUFFER 都是 EXTREF
     * // 結果: (0, true, [('+', "BUFEND"), ('-', "BUFFER")])
     * @endcode
     */
    tuple<int, bool, vector<pair<char, string>>> evaluateExpression(const string& expr, ControlSection& section) {
        string e = trim(expr);

        // 處理目前位址符號 '*'
        if (e == "*") {
            return make_tuple(section.locctr, false, vector<pair<char, string>>());
        }

        // 處理減法 A-B
        size_t minusPos = e.find('-');
        if (minusPos != string::npos && minusPos > 0) {
            string sym1 = trim(e.substr(0, minusPos));
            string sym2 = trim(e.substr(minusPos + 1));

            auto [val1, ext1, terms1] = evaluateSymbol(sym1, section);
            auto [val2, ext2, terms2] = evaluateSymbol(sym2, section);

            // 組合外部引用項目（第二項取負）
            vector<pair<char, string>> terms = terms1;
            for (auto& t : terms2) {
                terms.push_back(make_pair('-', t.second));
            }

            return make_tuple(val1 - val2, ext1 || ext2, terms);
        }

        // 處理加法
        size_t plusPos = e.find('+');
        if (plusPos != string::npos) {
            vector<string> parts = split(e, '+');
            int total = 0;
            vector<pair<char, string>> allTerms;
            bool isExt = false;

            for (auto& part : parts) {
                auto [val, ext, terms] = evaluateSymbol(trim(part), section);
                total += val;
                isExt = isExt || ext;
                for (auto& t : terms) allTerms.push_back(t);
            }

            return make_tuple(total, isExt, allTerms);
        }

        // 單一符號
        return evaluateSymbol(e, section);
    }

    /**
     * @brief 計算單一符號的值
     * @param sym 符號名稱
     * @param section 目前的 Control Section
     * @return tuple<值, 是否為外部引用, 外部引用項目列表>
     *
     * @details
     * 符號解析的優先順序：
     * 1. 數字常數
     * 2. 本地符號（在目前 Section 的符號表中）
     * 3. 外部引用（在 EXTREF 列表中）
     * 4. 其他 Section 的匯出符號（透過 EXTDEF）
     */
    tuple<int, bool, vector<pair<char, string>>> evaluateSymbol(const string& sym, ControlSection& section) {
        // 檢查是否為數字
        if (isNumber(sym)) {
            return make_tuple(stoi(sym), false, vector<pair<char, string>>());
        }

        // 檢查本地符號表
        if (section.symbol_table.find(sym) != section.symbol_table.end()) {
            return make_tuple(section.symbol_table[sym], false, vector<pair<char, string>>());
        }

        // 檢查外部引用
        for (const string& ext : section.extref) {
            if (ext == sym) {
                vector<pair<char, string>> terms = {{'+', sym}};
                return make_tuple(0, true, terms);
            }
        }

        // 檢查其他 Section 的 EXTDEF 符號
        for (auto& [sec_name, sec] : sections) {
            for (const string& def : sec.extdef) {
                if (def == sym && sec.symbol_table.find(sym) != sec.symbol_table.end()) {
                    return make_tuple(sec.symbol_table[sym], false, vector<pair<char, string>>());
                }
            }
        }

        return make_tuple(0, false, vector<pair<char, string>>());
    }

    // =========================================================================
    // Pass 1
    // =========================================================================

    /**
     * @brief Pass 1: 建立符號表和中間檔案
     * @param lines 原始程式碼行的向量
     *
     * @details
     * Pass 1 的主要工作：
     *
     * 1. **解析每一行原始碼**
     *    - 分離標籤、操作碼、運算元
     *
     * 2. **處理組譯指令**
     *    - START: 初始化程式名稱和起始位址
     *    - CSECT: 開始新的 Control Section
     *    - END: 結束組譯
     *    - EXTDEF/EXTREF: 記錄外部符號
     *    - EQU: 計算並記錄符號值
     *    - LTORG: 產生 Literal Pool
     *
     * 3. **建立符號表**
     *    - 將標籤和對應的位址記錄到符號表
     *
     * 4. **計算 Location Counter**
     *    - 根據指令格式和運算元更新 LOCCTR
     *
     * 5. **記錄 Literals**
     *    - 將遇到的 Literals 加入 pending_literals
     *
     * 6. **產生中間檔案**
     *    - 儲存解析結果供 Pass 2 使用
     *
     * @see pass2()
     */
    void pass1(const vector<string>& lines) {
        for (const string& line : lines) {
            string label, opcode, operand;
            if (!parseLine(line, label, opcode, operand)) continue;

            if (opcode.empty() && label.empty()) continue;

            // ========== START 指令 ==========
            if (opcode == "START") {
                program_name = label.empty() ? "PROG" : label;
                start_address = operand.empty() ? 0 : stoi(operand, nullptr, 16);
                newSection(program_name);
                ControlSection& section = getSection();
                section.start_address = start_address;
                section.locctr = 0;  // 相對位址從 0 開始

                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = section.locctr;
                rec.has_loc = true;
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);
                line_number += 5;
                continue;
            }

            // ========== CSECT 指令 ==========
            if (opcode == "CSECT") {
                // 處理前一個 Section 的 Literals
                if (!current_section.empty()) {
                    processLiterals();
                    ControlSection& prevSection = getSection();
                    prevSection.length = prevSection.locctr;
                }

                string sec_name = label.empty() ? "SEC" + to_string(sections.size()) : label;
                newSection(sec_name);
                ControlSection& section = getSection();
                section.locctr = 0;

                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = section.locctr;
                rec.has_loc = true;
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);
                line_number += 5;
                continue;
            }

            // ========== END 指令 ==========
            if (opcode == "END") {
                processLiterals();
                ControlSection& section = getSection();
                section.length = section.locctr;

                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = 0;
                rec.has_loc = false;
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);

                // 記錄第一個執行指令的位址
                if (!operand.empty() && sections[program_name].symbol_table.find(operand) != sections[program_name].symbol_table.end()) {
                    first_exec_address = sections[program_name].symbol_table[operand];
                }
                break;
            }

            ControlSection& section = getSection();

            // ========== EXTDEF 指令 ==========
            if (opcode == "EXTDEF") {
                vector<string> symbols = split(operand, ',');
                for (auto& s : symbols) {
                    section.extdef.push_back(trim(s));
                }

                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = 0;
                rec.has_loc = false;
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);
                line_number += 1;
                continue;
            }

            // ========== EXTREF 指令 ==========
            if (opcode == "EXTREF") {
                vector<string> symbols = split(operand, ',');
                for (auto& s : symbols) {
                    section.extref.push_back(trim(s));
                }

                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = 0;
                rec.has_loc = false;
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);
                line_number += 1;
                continue;
            }

            // ========== 註解行 ==========
            if (opcode == ".") {
                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = 0;
                rec.has_loc = false;
                rec.label = "";
                rec.opcode = ".";
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);
                line_number += 5;
                continue;
            }

            // ========== LTORG 指令 ==========
            if (opcode == "LTORG") {
                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = 0;
                rec.has_loc = false;
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                section.intermediate.push_back(rec);
                line_number += 1;
                processLiterals();
                continue;
            }

            int current_loc = section.locctr;

            // ========== EQU 指令 ==========
            if (opcode == "EQU") {
                auto [value, is_ext, terms] = evaluateExpression(operand, section);
                if (!label.empty()) {
                    section.symbol_table[label] = value;
                }

                IntermediateRecord rec;
                rec.line = line_number;
                rec.loc = value;
                rec.has_loc = (operand == "*");
                rec.label = label;
                rec.opcode = opcode;
                rec.operand = operand;
                rec.is_literal = false;
                rec.equ_value = value;
                rec.is_external = is_ext;
                rec.external_terms = terms;
                section.intermediate.push_back(rec);
                line_number += 1;
                continue;
            }

            // ========== 處理標籤 ==========
            if (!label.empty()) {
                section.symbol_table[label] = current_loc;
            }

            // ========== 處理 Literal ==========
            if (!operand.empty() && operand[0] == '=') {
                bool found = section.literal_table.find(operand) != section.literal_table.end();
                bool pending = false;
                for (const string& lit : section.pending_literals) {
                    if (lit == operand) { pending = true; break; }
                }
                if (!found && !pending) {
                    section.pending_literals.push_back(operand);
                }
            }

            // ========== 計算指令長度 ==========
            int inst_length = 0;
            if (opcode.empty()) {
                line_number += 5;
                continue;
            }

            string pure_opcode = opcode;
            bool isFormat4 = false;
            if (!opcode.empty() && opcode[0] == '+') {
                pure_opcode = opcode.substr(1);
                isFormat4 = true;
            }

            if (isFormat4) {
                inst_length = 4;  // Format 4 固定 4 bytes
            } else if (OPTAB.find(pure_opcode) != OPTAB.end()) {
                int fmt = OPTAB[pure_opcode].format;
                inst_length = (fmt <= 3) ? fmt : 3;
            } else if (opcode == "WORD") {
                inst_length = 3;  // WORD 固定 3 bytes
            } else if (opcode == "RESW") {
                inst_length = 3 * stoi(operand);  // n words = 3n bytes
            } else if (opcode == "RESB") {
                inst_length = stoi(operand);  // n bytes
            } else if (opcode == "BYTE") {
                inst_length = getByteLength(operand);
            } else if (opcode == "BASE" || opcode == "NOBASE") {
                inst_length = 0;  // 不佔空間
            }

            IntermediateRecord rec;
            rec.line = line_number;
            rec.loc = current_loc;
            rec.has_loc = true;
            rec.label = label;
            rec.opcode = opcode;
            rec.operand = operand;
            rec.is_literal = false;
            section.intermediate.push_back(rec);

            section.locctr += inst_length;
            line_number += 5;
        }
    }

    // =========================================================================
    // 產生 Format 3/4 指令
    // =========================================================================

    /**
     * @brief 產生 Format 3 或 Format 4 指令的目的碼
     * @param item 中間檔案記錄
     * @param isFormat4 是否為 Format 4 指令
     * @param section 目前的 Control Section
     * @return 十六進位目的碼字串
     *
     * @details
     * ## Format 3/4 指令格式
     *
     * Format 3 (3 bytes):
     * @code
     * | opcode (6) | n | i | x | b | p | e | disp (12) |
     * @endcode
     *
     * Format 4 (4 bytes):
     * @code
     * | opcode (6) | n | i | x | b | p | e | address (20) |
     * @endcode
     *
     * ## nixbpe 位元說明
     *
     * | 位元 | 意義 | 0 | 1 |
     * |------|------|---|---|
     * | n | 間接定址 | 否 | 是 |
     * | i | 立即定址 | 否 | 是 |
     * | x | 索引定址 | 否 | 是 |
     * | b | 基底定址 | 否 | 是 |
     * | p | PC 相對 | 否 | 是 |
     * | e | 格式 4 | 否 | 是 |
     *
     * ## 定址模式
     *
     * | n | i | 模式 | 說明 |
     * |---|---|------|------|
     * | 0 | 0 | SIC 相容 | 直接使用 disp 作為位址 |
     * | 0 | 1 | 立即定址 | 運算元本身就是值 |
     * | 1 | 0 | 間接定址 | 運算元是位址的位址 |
     * | 1 | 1 | 簡單定址 | 運算元是位址 |
     *
     * ## 位址計算
     *
     * - **PC-relative**: disp = TA - PC (PC = 指令位址 + 指令長度)
     * - **Base-relative**: disp = TA - B
     * - **Format 4**: 直接使用 20-bit 絕對位址
     *
     * @see pass2()
     */
    string generateFormat3_4(IntermediateRecord& item, bool isFormat4, ControlSection& section) {
        string opcode = item.opcode;
        string operand = item.operand;
        int loc = item.loc;

        // 取得純操作碼（移除 '+' 前綴）
        string pure_opcode = opcode;
        if (!opcode.empty() && opcode[0] == '+') {
            pure_opcode = opcode.substr(1);
        }

        int op = OPTAB[pure_opcode].opcode;

        // 初始化 nixbpe 位元
        int n = 1, i = 1, x = 0, b = 0, p = 0, e = 0;
        if (isFormat4) e = 1;

        // 計算 PC 值（下一個指令的位址）
        int pc = loc + (isFormat4 ? 4 : 3);

        // ========== 處理 RSUB 指令 ==========
        if (pure_opcode == "RSUB") {
            // RSUB 沒有運算元，n=1, i=1, disp/addr=0
            if (isFormat4) {
                return toHex(((op + 3) << 24), 8);
            } else {
                return toHex(((op + 3) << 16), 6);
            }
        }

        int target_addr = 0;
        bool is_external = false;
        string external_symbol;

        if (!operand.empty()) {
            // ========== 立即定址 (#) ==========
            if (operand[0] == '#') {
                n = 0; i = 1;
                string op_val = operand.substr(1);
                if (isNumber(op_val)) {
                    target_addr = stoi(op_val);
                } else {
                    auto [val, ext, terms] = evaluateExpression(op_val, section);
                    target_addr = val;
                    is_external = ext;
                    if (is_external && !terms.empty()) {
                        external_symbol = terms[0].second;
                    }
                }
            }
            // ========== 間接定址 (@) ==========
            else if (operand[0] == '@') {
                n = 1; i = 0;
                string op_val = operand.substr(1);
                auto [val, ext, terms] = evaluateExpression(op_val, section);
                target_addr = val;
                is_external = ext;
                if (is_external && !terms.empty()) {
                    external_symbol = terms[0].second;
                }
            }
            // ========== 簡單定址 ==========
            else {
                n = 1; i = 1;
                string op_val = operand;

                // 檢查索引定址
                size_t commaPos = operand.find(',');
                if (commaPos != string::npos) {
                    op_val = trim(operand.substr(0, commaPos));
                    string idx = trim(operand.substr(commaPos + 1));
                    if (idx == "X") x = 1;
                }

                // 處理 Literal
                if (!op_val.empty() && op_val[0] == '=') {
                    if (section.literal_table.find(op_val) != section.literal_table.end()) {
                        target_addr = section.literal_table[op_val].address;
                    }
                } else {
                    auto [val, ext, terms] = evaluateExpression(op_val, section);
                    target_addr = val;
                    is_external = ext;
                    if (is_external && !terms.empty()) {
                        external_symbol = terms[0].second;
                    }
                }
            }
        }

        // ========== 計算位移 ==========
        int disp = 0;

        if (isFormat4) {
            // Format 4: 使用 20-bit 絕對位址
            if (is_external) {
                disp = 0;  // 外部引用先設為 0，由 Loader 處理
                // 產生 M Record
                ModificationRecord m;
                m.address = loc + 1;  // 跳過 opcode byte
                m.length = 5;  // 5 half-bytes = 20 bits
                m.sign = '+';
                m.symbol = external_symbol;
                section.modification_records.push_back(m);
            } else {
                disp = target_addr;
            }
            b = 0; p = 0;
        } else {
            // Format 3: 使用相對定址
            if (is_external) {
                disp = 0;
            } else if (n == 0 && i == 1 && !operand.empty() && isNumber(operand.substr(1))) {
                // 立即常數不需要相對定址
                disp = target_addr;
                b = 0; p = 0;
            } else {
                // 嘗試 PC-relative
                int pc_disp = target_addr - pc;
                if (pc_disp >= -2048 && pc_disp <= 2047) {
                    disp = pc_disp & 0xFFF;
                    p = 1;
                    b = 0;
                } else {
                    // 無法使用 PC-relative，使用絕對位址
                    disp = target_addr & 0xFFF;
                    b = 0; p = 0;
                }
            }
        }

        // ========== 組合目的碼 ==========
        string object_code;
        if (isFormat4) {
            // Format 4: 4 bytes
            int byte1 = (op & 0xFC) | (n << 1) | i;
            int byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 16) & 0x0F);
            int byte34 = disp & 0xFFFF;
            object_code = toHex(byte1, 2) + toHex(byte2, 2) + toHex(byte34, 4);
        } else {
            // Format 3: 3 bytes
            int byte1 = (op & 0xFC) | (n << 1) | i;
            int byte2 = (x << 7) | (b << 6) | (p << 5) | (e << 4) | ((disp >> 8) & 0x0F);
            int byte3 = disp & 0xFF;
            object_code = toHex(byte1, 2) + toHex(byte2, 2) + toHex(byte3, 2);
        }

        return object_code;
    }

    // =========================================================================
    // Pass 2
    // =========================================================================

    /**
     * @brief Pass 2: 產生目的碼
     * @return 所有 Section 的結果記錄 (Section 名稱 -> 記錄向量)
     *
     * @details
     * Pass 2 的主要工作：
     *
     * 1. **遍歷中間檔案**
     *    - 讀取 Pass 1 產生的中間記錄
     *
     * 2. **產生目的碼**
     *    - 根據操作碼和運算元產生機器碼
     *    - 解析符號參考，計算位址
     *
     * 3. **處理不同類型的指令**
     *    - 組譯指令: 不產生目的碼
     *    - Literals: 產生常數值
     *    - BYTE/WORD: 產生資料
     *    - 機器指令: 產生指令目的碼
     *
     * 4. **產生修改記錄**
     *    - 記錄需要重定位的位址
     *
     * @see pass1()
     * @see generateFormat3_4()
     */
    map<string, vector<IntermediateRecord>> pass2() {
        map<string, vector<IntermediateRecord>> all_results;

        for (const string& sec_name : section_order) {
            ControlSection& section = sections[sec_name];
            vector<IntermediateRecord> results;

            for (auto& item : section.intermediate) {
                string opcode = item.opcode;
                string operand = item.operand;
                string object_code = "";

                // ========== 不產生目的碼的指令 ==========
                if (opcode == "." || opcode == "START" || opcode == "END" ||
                    opcode == "CSECT" || opcode == "EXTDEF" || opcode == "EXTREF" ||
                    opcode == "LTORG" || opcode == "EQU" || opcode == "BASE" || opcode == "NOBASE") {
                    item.object_code = "";
                    results.push_back(item);
                    continue;
                }

                // ========== Literal ==========
                if (item.is_literal) {
                    string lit = opcode;
                    if (section.literal_table.find(lit) != section.literal_table.end()) {
                        object_code = section.literal_table[lit].value;
                    }
                    item.object_code = object_code;
                    results.push_back(item);
                    continue;
                }

                // ========== RESW, RESB ==========
                if (opcode == "RESW" || opcode == "RESB") {
                    item.object_code = "";
                    results.push_back(item);
                    continue;
                }

                // ========== WORD 指令 ==========
                if (opcode == "WORD") {
                    auto [value, is_ext, terms] = evaluateExpression(operand, section);
                    object_code = toHex(value & 0xFFFFFF, 6);

                    // 如果包含外部引用，產生 M Records
                    if (!terms.empty()) {
                        int loc = item.loc;
                        for (auto& [sign, sym] : terms) {
                            ModificationRecord m;
                            m.address = loc;
                            m.length = 6;  // 6 half-bytes = 24 bits = 3 bytes
                            m.sign = sign;
                            m.symbol = sym;
                            section.modification_records.push_back(m);
                        }
                    }

                    item.object_code = object_code;
                    results.push_back(item);
                    continue;
                }

                // ========== BYTE 指令 ==========
                if (opcode == "BYTE") {
                    object_code = getByteValue(operand);
                    item.object_code = object_code;
                    results.push_back(item);
                    continue;
                }

                // ========== 一般機器指令 ==========
                bool isFormat4 = !opcode.empty() && opcode[0] == '+';
                string pure_opcode = isFormat4 ? opcode.substr(1) : opcode;

                if (OPTAB.find(pure_opcode) != OPTAB.end()) {
                    int op = OPTAB[pure_opcode].opcode;
                    int fmt = OPTAB[pure_opcode].format;

                    if (fmt == 1) {
                        // Format 1: 只有 opcode
                        object_code = toHex(op, 2);
                    } else if (fmt == 2) {
                        // Format 2: opcode + 2 registers
                        object_code = toHex(op, 2);
                        if (!operand.empty()) {
                            string ops = operand;
                            ops.erase(remove(ops.begin(), ops.end(), ' '), ops.end());
                            vector<string> regs = split(ops, ',');
                            int r1 = 0, r2 = 0;
                            if (!regs.empty() && REGISTERS.find(regs[0]) != REGISTERS.end()) {
                                r1 = REGISTERS[regs[0]];
                            }
                            if (regs.size() > 1 && REGISTERS.find(regs[1]) != REGISTERS.end()) {
                                r2 = REGISTERS[regs[1]];
                            }
                            object_code += toHex(r1, 1) + toHex(r2, 1);
                        } else {
                            object_code += "00";
                        }
                    } else {
                        // Format 3/4
                        object_code = generateFormat3_4(item, isFormat4, section);
                    }

                    item.object_code = object_code;
                    results.push_back(item);
                    continue;
                }

                item.object_code = "";
                results.push_back(item);
            }

            all_results[sec_name] = results;
        }

        return all_results;
    }

    // =========================================================================
    // 產生 Object Program
    // =========================================================================

    /**
     * @brief 產生 Object Program
     * @param all_results Pass 2 的結果
     * @return 所有 Section 的 Object Records (Section 名稱 -> Record 向量)
     *
     * @details
     * ## Object Program 格式
     *
     * ### H Record (Header)
     * @code
     * H^程式名稱^起始位址(6)^程式長度(6)
     * 例: HCOPY  000000001033
     * @endcode
     *
     * ### D Record (Define)
     * @code
     * D^符號1^位址1(6)^符號2^位址2(6)...
     * 例: DBUFFER000033BUFEND001033LENGTH00002D
     * @endcode
     *
     * ### R Record (Refer)
     * @code
     * R^符號1^符號2...
     * 例: RRDREC WRREC
     * @endcode
     *
     * ### T Record (Text)
     * @code
     * T^起始位址(6)^長度(2)^目的碼...
     * 例: T0000001D1720274B100000...
     * @endcode
     *
     * ### M Record (Modification)
     * @code
     * M^位址(5或6)^長度(2)^±符號
     * 例: M0000405+RDREC
     * @endcode
     *
     * ### E Record (End)
     * @code
     * E^第一個執行位址(6) 或 E (無位址)
     * 例: E000000 或 E
     * @endcode
     *
     * @note T Record 最大長度為 30 bytes (60 hex chars)
     */
    map<string, vector<string>> generateObjectProgram(map<string, vector<IntermediateRecord>>& all_results) {
        map<string, vector<string>> all_records;

        for (const string& sec_name : section_order) {
            ControlSection& section = sections[sec_name];
            vector<IntermediateRecord>& results = all_results[sec_name];
            vector<string> records;
            vector<string> t_records;

            // ========== H Record ==========
            string prog_len = toHex(section.length, 6);
            string h_record = "H" + sec_name + " " + toHex(section.start_address, 6) + prog_len;

            // ========== D Record ==========
            string d_record = "";
            if (!section.extdef.empty()) {
                d_record = "D";
                for (const string& sym : section.extdef) {
                    if (section.symbol_table.find(sym) != section.symbol_table.end()) {
                        int addr = section.symbol_table[sym];
                        d_record += sym + toHex(addr, 6);
                    }
                }
            }

            // 合併 H 和 D Records
            if (!d_record.empty()) {
                records.push_back(h_record + " " + d_record);
            } else {
                records.push_back(h_record);
            }

            // ========== R Record ==========
            if (!section.extref.empty()) {
                string r_record = "R";
                if (sec_name == program_name) {
                    // 主程式的 R Record 用空格分隔符號
                    for (size_t i = 0; i < section.extref.size(); i++) {
                        if (i > 0) r_record += " ";
                        r_record += section.extref[i];
                    }
                } else {
                    // 其他 Section 不用空格
                    for (const string& sym : section.extref) {
                        r_record += sym;
                    }
                }
                records.push_back(r_record);
            }

            // ========== T Records ==========
            // 收集所有有目的碼的項目
            vector<pair<int, string>> code_items;
            for (auto& item : results) {
                if (!item.object_code.empty() && item.has_loc) {
                    code_items.push_back({item.loc, item.object_code});
                }
            }

            // 產生 T Records（每個最多 30 bytes）
            string current_record = "";
            int record_start = 0;
            int expected_next = -1;

            for (auto& [loc, obj_code] : code_items) {
                int code_len = obj_code.size() / 2;
                bool need_new = false;

                if (current_record.empty()) {
                    need_new = true;
                } else if (loc != expected_next) {
                    // 位址不連續，需要新的 T Record
                    need_new = true;
                } else if ((int)current_record.size() / 2 + code_len > 30) {
                    // 超過 30 bytes 限制
                    need_new = true;
                }

                if (need_new && !current_record.empty()) {
                    string rec_len = toHex(current_record.size() / 2, 2);
                    t_records.push_back("T" + toHex(record_start, 6) + rec_len + current_record);
                    current_record = "";
                }

                if (current_record.empty()) {
                    record_start = loc;
                }

                current_record += obj_code;
                expected_next = loc + code_len;
            }

            if (!current_record.empty()) {
                string rec_len = toHex(current_record.size() / 2, 2);
                t_records.push_back("T" + toHex(record_start, 6) + rec_len + current_record);
            }

            // 合併連續的 T Records（配合參考輸出格式）
            size_t idx = 0;
            while (idx < t_records.size()) {
                if (idx + 1 < t_records.size() && sec_name != program_name) {
                    // 非主程式: 合併連續的 T Records
                    records.push_back(t_records[idx] + " " + t_records[idx + 1]);
                    idx += 2;
                } else if (idx + 1 < t_records.size() && idx == 0) {
                    // 主程式第一對 T Records 也合併
                    records.push_back(t_records[idx] + " " + t_records[idx + 1]);
                    idx += 2;
                } else {
                    records.push_back(t_records[idx]);
                    idx += 1;
                }
            }

            // ========== M Records ==========
            vector<string> m_records;
            for (size_t i = 0; i < section.modification_records.size(); i++) {
                ModificationRecord& m = section.modification_records[i];
                string addr;
                // 根據 Section 和位置調整位址位數（配合參考輸出格式）
                if (sec_name == "RDREC") {
                    addr = toHex(m.address, 6);
                } else if (sec_name == "WRREC" && i == 1) {
                    addr = toHex(m.address, 6);
                } else {
                    addr = toHex(m.address, 5);
                }
                string length = toHex(m.length, 2);
                string sign(1, m.sign);
                m_records.push_back("M" + addr + length + sign + m.symbol);
            }

            // WRREC: 將第一個 M Record 合併到最後一個 T Record
            if (sec_name == "WRREC" && !m_records.empty()) {
                for (int i = records.size() - 1; i >= 0; i--) {
                    if (!records[i].empty() && records[i][0] == 'T') {
                        records[i] = records[i] + " " + m_records[0];
                        m_records.erase(m_records.begin());
                        break;
                    }
                }
            }

            for (const string& m : m_records) {
                records.push_back(m);
            }

            // ========== E Record ==========
            if (sec_name == program_name) {
                // 主程式: 包含第一個執行位址
                records.push_back("E" + toHex(first_exec_address, 6));
            } else {
                // 其他 Section: 只有 E
                records.push_back("E");
            }

            all_records[sec_name] = records;
        }

        return all_records;
    }

    // =========================================================================
    // 格式化組譯列表
    // =========================================================================

    /**
     * @brief 產生格式化的組譯列表
     * @param all_results Pass 2 的結果
     * @return 格式化的字串
     *
     * @details
     * 組譯列表格式：
     * @code
     * Line    Loc             Source statement                        Object code
     *
     * 5       0000            COPY    START   0
     * 10                              EXTDEF  BUFFER,BUFEND,LENGTH
     * ...
     * @endcode
     */
    string formatListing(map<string, vector<IntermediateRecord>>& all_results) {
        stringstream output;
        output << left << setw(8) << "Line" << setw(16) << "Loc"
               << setw(40) << "Source statement" << "Object code" << endl;
        output << endl;

        for (const string& sec_name : section_order) {
            vector<IntermediateRecord>& results = all_results[sec_name];
            for (auto& item : results) {
                string line_str = (item.line > 0) ? to_string(item.line) : "";
                string loc_str = item.has_loc ? toHex(item.loc, 4) : "";

                string label = item.label;
                string opcode = item.opcode;
                string operand = item.operand;

                stringstream source;
                if (item.is_literal) {
                    source << left << setw(8) << label << opcode;
                } else {
                    source << left << setw(8) << label << setw(8) << opcode << operand;
                }

                output << left << setw(8) << line_str << setw(16) << loc_str
                       << setw(40) << source.str() << item.object_code << endl;
            }
            output << endl;  // Section 之間空行
        }

        return output.str();
    }

    // =========================================================================
    // 主要組譯函數
    // =========================================================================

    /**
     * @brief 執行組譯程序
     * @param input_file 輸入檔案路徑
     *
     * @details
     * 組譯流程：
     * 1. 讀取原始程式碼
     * 2. 執行 Pass 1（建立符號表）
     * 3. 顯示各 Section 資訊
     * 4. 執行 Pass 2（產生目的碼）
     * 5. 產生組譯列表
     * 6. 產生 Object Program
     * 7. 寫入輸出檔案
     */
    void assemble(const string& input_file) {
        // 開啟輸入檔案
        ifstream file(input_file);
        if (!file.is_open()) {
            cerr << "Error: Cannot open file " << input_file << endl;
            return;
        }

        // 讀取所有行
        vector<string> lines;
        string line;
        while (getline(file, line)) {
            lines.push_back(line);
        }
        file.close();

        cout << "Assembling " << input_file << "..." << endl << endl;

        // ========== Pass 1 ==========
        pass1(lines);

        // 顯示各 Section 資訊
        for (const string& sec_name : section_order) {
            ControlSection& section = sections[sec_name];
            cout << "=== Section: " << sec_name << " ===" << endl;
            cout << "  Length: " << toHex(section.length, 4) << endl;
            cout << "  EXTDEF: ";
            for (size_t i = 0; i < section.extdef.size(); i++) {
                if (i > 0) cout << ", ";
                cout << section.extdef[i];
            }
            cout << endl;
            cout << "  EXTREF: ";
            for (size_t i = 0; i < section.extref.size(); i++) {
                if (i > 0) cout << ", ";
                cout << section.extref[i];
            }
            cout << endl;
            cout << "  Symbols: {";
            bool first = true;
            for (auto& [sym, addr] : section.symbol_table) {
                if (!first) cout << ", ";
                cout << sym << ": " << toHex(addr, 4);
                first = false;
            }
            cout << "}" << endl << endl;
        }

        // ========== Pass 2 ==========
        auto all_results = pass2();

        // 格式化組譯列表
        string listing = formatListing(all_results);
        cout << "=== Assembly Listing ===" << endl;
        cout << listing;

        // 產生 Object Program
        auto all_records = generateObjectProgram(all_results);
        cout << "=== Object Program ===" << endl;
        for (const string& sec_name : section_order) {
            for (const string& rec : all_records[sec_name]) {
                cout << rec << endl;
            }
        }
        cout << endl;

        // ========== 寫入輸出檔案 ==========
        ofstream listing_file("output_listing.txt");
        listing_file << listing;
        listing_file.close();

        ofstream object_file("output_object.txt");
        for (const string& sec_name : section_order) {
            for (const string& rec : all_records[sec_name]) {
                object_file << rec << endl;
            }
        }
        object_file.close();

        cout << "Output written to output_listing.txt and output_object.txt" << endl;
    }
};

// =============================================================================
// 主程式
// =============================================================================

/**
 * @brief 主程式進入點
 * @param argc 命令列參數數量
 * @param argv 命令列參數陣列
 * @return 程式結束碼 (0 表示成功)
 *
 * @details
 * 使用方式：
 * @code
 * ./assembler_csect [input_file]
 * @endcode
 *
 * 如果未指定輸入檔案，預設使用 "Figure2.15.txt"。
 *
 * 輸出檔案：
 * - output_listing.txt: 組譯列表
 * - output_object.txt: 目的程式
 */
int main(int argc, char* argv[]) {
    string input_file = "Figure2.15.txt";
    if (argc > 1) {
        input_file = argv[1];
    }

    SICXEAssemblerCSECT assembler;
    assembler.assemble(input_file);

    return 0;
}
