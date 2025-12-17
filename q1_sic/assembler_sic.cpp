/**
 * @file assembler_sic.cpp
 * @brief SIC 組譯器 - 雙通道組譯器實作 (Q1 - 70分)
 * @author System Programming Course
 * @version 1.0
 * @date 2024
 *
 * @details
 * 本程式實作了一個完整的 SIC (Simplified Instructional Computer) 組譯器。
 * 採用經典的雙通道 (Two-Pass) 組譯演算法：
 *
 * - **Pass 1**: 掃描原始程式碼，建立符號表 (Symbol Table)，計算每個指令的位址
 * - **Pass 2**: 根據符號表產生目的碼 (Object Code)，生成組譯列表和目的程式
 *
 * @section input_output 輸入/輸出
 * - 輸入: Figure 2.1 (SIC 組合語言原始碼)
 * - 輸出:
 *   - Figure 2.2 格式的組譯列表 (Assembly Listing)
 *   - Figure 2.3 格式的目的程式 (Object Program)
 *
 * @section features 支援功能
 * - 所有 SIC 基本指令 (如 LDA, STA, JSUB, RSUB 等)
 * - 組譯器指引 (Directives): START, END, BYTE, WORD, RESW, RESB
 * - 索引定址模式 (Indexed Addressing): BUFFER,X
 * - 符號參考與解析
 * - H/T/E 記錄格式的目的程式輸出
 *
 * @section compilation 編譯方式
 * @code
 * g++ -std=c++17 -o assembler_sic assembler_sic.cpp
 * @endcode
 *
 * @section usage 使用方式
 * @code
 * ./assembler_sic [input_file]
 * @endcode
 * 預設輸入檔案為 Figure2.1.txt
 */

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <iomanip>
#include <algorithm>
#include <cctype>

/**
 * @namespace SICAssembler
 * @brief SIC 組譯器的命名空間，包含所有相關類別和函數
 */
namespace SICAssembler {

// =============================================================================
// 常數定義
// =============================================================================

/**
 * @brief SIC 指令格式長度 (位元組)
 * @details SIC 所有指令都是 3 位元組 (24 bits) 格式：
 *          - 8 bits: 操作碼 (Opcode)
 *          - 1 bit: 索引旗標 (Indexed flag)
 *          - 15 bits: 位址 (Address)
 */
constexpr int SIC_INSTRUCTION_LENGTH = 3;

/**
 * @brief WORD 指令的長度 (位元組)
 * @details WORD 指令保留一個字組 (3 bytes) 的空間存放整數值
 */
constexpr int WORD_LENGTH = 3;

/**
 * @brief T Record 最大長度 (位元組)
 * @details 根據 SIC 目的程式格式，每個 T Record 最多包含 30 bytes 的目的碼
 */
constexpr int MAX_RECORD_LENGTH = 30;

/**
 * @brief 索引定址的位元遮罩
 * @details 當使用索引定址時 (如 BUFFER,X)，需要將位址的最高位元設為 1
 *          0x8000 = 1000 0000 0000 0000 (binary)
 */
constexpr int INDEXED_FLAG = 0x8000;


// =============================================================================
// OPTAB: 操作碼表
// =============================================================================

/**
 * @var OPTAB
 * @brief SIC 操作碼表 (Operation Code Table)
 *
 * @details
 * 此表包含所有 SIC 機器指令的操作碼對應。
 * 每個指令對應一個 8-bit 的操作碼值 (0x00 - 0xFF)。
 *
 * 指令分類：
 * - **載入/儲存指令**: LDA, LDX, LDL, STA, STX, STL, LDCH, STCH
 * - **算術運算指令**: ADD, SUB, MUL, DIV
 * - **比較指令**: COMP
 * - **跳躍指令**: J, JEQ, JGT, JLT, JSUB, RSUB
 * - **邏輯運算指令**: AND, OR
 * - **I/O 指令**: RD, WD, TD
 * - **索引暫存器指令**: TIX
 * - **其他**: STSW
 *
 * @note 操作碼值來自 SIC 機器規格書
 */
const std::map<std::string, int> OPTAB = {
    {"ADD",  0x18},  ///< 加法: A <- (A) + (m..m+2)
    {"AND",  0x40},  ///< 邏輯 AND: A <- (A) & (m..m+2)
    {"COMP", 0x28},  ///< 比較: (A) : (m..m+2)，設定條件碼
    {"DIV",  0x24},  ///< 除法: A <- (A) / (m..m+2)
    {"J",    0x3C},  ///< 無條件跳躍: PC <- m
    {"JEQ",  0x30},  ///< 相等時跳躍: if CC = '=' then PC <- m
    {"JGT",  0x34},  ///< 大於時跳躍: if CC = '>' then PC <- m
    {"JLT",  0x38},  ///< 小於時跳躍: if CC = '<' then PC <- m
    {"JSUB", 0x48},  ///< 跳躍至副程式: L <- (PC); PC <- m
    {"LDA",  0x00},  ///< 載入累加器: A <- (m..m+2)
    {"LDCH", 0x50},  ///< 載入字元: A[rightmost byte] <- (m)
    {"LDL",  0x08},  ///< 載入連結暫存器: L <- (m..m+2)
    {"LDX",  0x04},  ///< 載入索引暫存器: X <- (m..m+2)
    {"MUL",  0x20},  ///< 乘法: A <- (A) * (m..m+2)
    {"OR",   0x44},  ///< 邏輯 OR: A <- (A) | (m..m+2)
    {"RD",   0xD8},  ///< 讀取裝置: A[rightmost byte] <- data from device
    {"RSUB", 0x4C},  ///< 從副程式返回: PC <- (L)
    {"STA",  0x0C},  ///< 儲存累加器: m..m+2 <- (A)
    {"STCH", 0x54},  ///< 儲存字元: m <- (A)[rightmost byte]
    {"STL",  0x14},  ///< 儲存連結暫存器: m..m+2 <- (L)
    {"STSW", 0xE8},  ///< 儲存狀態字組: m..m+2 <- (SW)
    {"STX",  0x10},  ///< 儲存索引暫存器: m..m+2 <- (X)
    {"SUB",  0x1C},  ///< 減法: A <- (A) - (m..m+2)
    {"TD",   0xE0},  ///< 測試裝置: CC <- test device
    {"TIX",  0x2C},  ///< 測試並增加索引: X <- (X) + 1; (X) : (m..m+2)
    {"WD",   0xDC},  ///< 寫入裝置: device <- (A)[rightmost byte]
};

/**
 * @var DIRECTIVES
 * @brief 組譯器指引列表
 *
 * @details
 * 組譯器指引 (Assembler Directives) 不會產生機器碼，
 * 而是指導組譯器如何處理程式。
 *
 * 支援的指引：
 * - **START**: 指定程式名稱和起始位址
 * - **END**: 標記程式結束，指定第一個執行指令
 * - **BYTE**: 產生字元或十六進位常數
 * - **WORD**: 產生一個字組的整數常數
 * - **RESW**: 保留指定數量的字組空間
 * - **RESB**: 保留指定數量的位元組空間
 */
const std::vector<std::string> DIRECTIVES = {
    "START", "END", "BYTE", "WORD", "RESW", "RESB"
};


// =============================================================================
// 資料結構
// =============================================================================

/**
 * @struct SourceLine
 * @brief 表示一行原始程式碼的結構
 *
 * @details
 * 此結構用於儲存解析後的原始程式碼行，包含：
 * - 行號 (用於組譯列表輸出)
 * - 位址 (Location Counter 的值)
 * - 標籤、操作碼、運算元
 * - 產生的目的碼
 */
struct SourceLine {
    int lineNumber;           ///< 行號 (以 5 遞增: 5, 10, 15, ...)
    int location;             ///< 位址 (Location Counter)
    std::string label;        ///< 標籤 (可為空)
    std::string opcode;       ///< 操作碼或指引
    std::string operand;      ///< 運算元 (可為空)
    std::string objectCode;   ///< 產生的目的碼 (十六進位字串)
    bool hasLocation;         ///< 是否有有效的位址值

    /**
     * @brief 預設建構函數
     */
    SourceLine() : lineNumber(0), location(0), hasLocation(false) {}
};


// =============================================================================
// 輔助函數
// =============================================================================

/**
 * @brief 去除字串前後的空白字元
 *
 * @param str 要處理的字串
 * @return 去除空白後的字串
 *
 * @details 移除字串開頭和結尾的空格、Tab、換行等空白字元
 *
 * @code
 * std::string s = "  hello world  ";
 * std::string result = trim(s);  // result = "hello world"
 * @endcode
 */
std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, last - first + 1);
}

/**
 * @brief 將字串轉換為大寫
 *
 * @param str 要轉換的字串
 * @return 轉換後的大寫字串
 *
 * @code
 * std::string s = "Hello";
 * std::string result = toUpper(s);  // result = "HELLO"
 * @endcode
 */
std::string toUpper(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return result;
}

/**
 * @brief 檢查字串是否為操作碼
 *
 * @param str 要檢查的字串
 * @return 如果是操作碼或指引則返回 true
 *
 * @details 檢查給定的字串是否存在於 OPTAB 或 DIRECTIVES 中
 */
bool isOpcode(const std::string& str) {
    std::string upper = toUpper(str);
    if (OPTAB.find(upper) != OPTAB.end()) return true;
    for (const auto& dir : DIRECTIVES) {
        if (upper == dir) return true;
    }
    return false;
}

/**
 * @brief 將整數轉換為指定寬度的十六進位字串
 *
 * @param value 要轉換的整數值
 * @param width 輸出字串的寬度 (預設為 0，表示不補零)
 * @return 十六進位字串 (大寫)
 *
 * @code
 * std::string hex = toHex(255, 4);  // hex = "00FF"
 * std::string hex2 = toHex(16);     // hex2 = "10"
 * @endcode
 */
std::string toHex(int value, int width = 0) {
    std::ostringstream oss;
    if (width > 0) {
        oss << std::uppercase << std::hex << std::setw(width) << std::setfill('0') << value;
    } else {
        oss << std::uppercase << std::hex << value;
    }
    return oss.str();
}

/**
 * @brief 計算 BYTE 運算元的長度
 *
 * @param operand BYTE 指令的運算元
 * @return 位元組長度
 *
 * @details
 * BYTE 指令支援兩種格式：
 * - C'...' : 字元常數，每個字元佔 1 byte
 * - X'...' : 十六進位常數，每 2 個十六進位數字佔 1 byte
 *
 * @code
 * int len1 = getByteLength("C'EOF'");  // len1 = 3 (E, O, F)
 * int len2 = getByteLength("X'F1'");   // len2 = 1
 * @endcode
 */
int getByteLength(const std::string& operand) {
    if (operand.size() < 3) return 0;

    if (operand[0] == 'C' && operand[1] == '\'' && operand.back() == '\'') {
        // 字元常數: C'...'
        return static_cast<int>(operand.length() - 3);
    } else if (operand[0] == 'X' && operand[1] == '\'' && operand.back() == '\'') {
        // 十六進位常數: X'...'
        return static_cast<int>((operand.length() - 3) / 2);
    }
    return 0;
}

/**
 * @brief 將 BYTE 運算元轉換為十六進位目的碼
 *
 * @param operand BYTE 指令的運算元
 * @return 十六進位目的碼字串
 *
 * @details
 * - C'EOF' -> "454F46" (ASCII: E=0x45, O=0x4F, F=0x46)
 * - X'F1'  -> "F1"
 *
 * @code
 * std::string code1 = getByteValue("C'EOF'");  // code1 = "454F46"
 * std::string code2 = getByteValue("X'F1'");   // code2 = "F1"
 * @endcode
 */
std::string getByteValue(const std::string& operand) {
    if (operand.size() < 3) return "";

    if (operand[0] == 'C' && operand[1] == '\'' && operand.back() == '\'') {
        // 字元常數: 將每個字元轉換為 ASCII 十六進位
        std::string result;
        for (size_t i = 2; i < operand.length() - 1; i++) {
            result += toHex(static_cast<unsigned char>(operand[i]), 2);
        }
        return result;
    } else if (operand[0] == 'X' && operand[1] == '\'' && operand.back() == '\'') {
        // 十六進位常數: 直接提取
        return toUpper(operand.substr(2, operand.length() - 3));
    }
    return "";
}

/**
 * @brief 使用 Tab 字元分割字串
 *
 * @param line 要分割的字串
 * @return 分割後的字串向量
 *
 * @details 將輸入字串以 Tab 字元為分隔符進行分割
 */
std::vector<std::string> splitByTab(const std::string& line) {
    std::vector<std::string> result;
    std::istringstream iss(line);
    std::string token;
    while (std::getline(iss, token, '\t')) {
        result.push_back(trim(token));
    }
    return result;
}

/**
 * @brief 使用空格分割字串
 *
 * @param str 要分割的字串
 * @return 分割後的字串向量 (不包含空字串)
 */
std::vector<std::string> splitBySpace(const std::string& str) {
    std::vector<std::string> result;
    std::istringstream iss(str);
    std::string token;
    while (iss >> token) {
        result.push_back(token);
    }
    return result;
}

/**
 * @brief 解析一行原始程式碼
 *
 * @param line 原始程式碼行
 * @param[out] label 解析出的標籤
 * @param[out] opcode 解析出的操作碼
 * @param[out] operand 解析出的運算元
 * @return 解析是否成功 (空行或無效行返回 false)
 *
 * @details
 * SIC 組合語言的格式為：
 * @code
 * [LABEL]    OPCODE    [OPERAND]    [COMMENT]
 * @endcode
 *
 * 欄位之間使用 Tab 或空格分隔。
 * 如果第一個欄位是操作碼，則沒有標籤。
 *
 * 特殊處理：
 * - 註解行以 '.' 開頭
 * - 某些行可能在單一欄位中包含多個元素
 */
bool parseLine(const std::string& line, std::string& label,
               std::string& opcode, std::string& operand) {
    label.clear();
    opcode.clear();
    operand.clear();

    std::string trimmedLine = trim(line);
    if (trimmedLine.empty()) return false;

    // 使用 Tab 分割
    std::vector<std::string> fields = splitByTab(line);

    // 收集非空欄位
    std::vector<std::string> nonEmpty;
    for (const auto& f : fields) {
        std::string t = trim(f);
        if (!t.empty()) {
            nonEmpty.push_back(t);
        }
    }

    if (nonEmpty.empty()) return false;

    // 處理註解
    if (nonEmpty[0] == ".") {
        opcode = ".";
        if (nonEmpty.size() > 1) {
            operand = nonEmpty[1];
        }
        return true;
    }

    std::string first = nonEmpty[0];
    std::vector<std::string> firstParts = splitBySpace(first);

    // 檢查第一個欄位是否包含多個元素
    if (firstParts.size() >= 2) {
        if (isOpcode(firstParts[1])) {
            label = firstParts[0];
            opcode = toUpper(firstParts[1]);
            if (firstParts.size() > 2) {
                operand = firstParts[2];
            } else if (nonEmpty.size() > 1) {
                operand = trim(nonEmpty[1]);
            }
            return true;
        } else if (isOpcode(firstParts[0])) {
            opcode = toUpper(firstParts[0]);
            operand = firstParts[1];
            return true;
        }
    }

    // 標準格式處理
    if (isOpcode(first)) {
        opcode = toUpper(first);
        if (nonEmpty.size() > 1) {
            operand = trim(nonEmpty[1]);
        }
    } else {
        label = first;
        if (nonEmpty.size() > 1) {
            std::string second = nonEmpty[1];
            std::vector<std::string> secondParts = splitBySpace(second);
            if (!secondParts.empty()) {
                opcode = toUpper(secondParts[0]);
                if (secondParts.size() > 1) {
                    operand = secondParts[1];
                } else if (nonEmpty.size() > 2) {
                    operand = trim(nonEmpty[2]);
                }
            }
        }
    }

    return !opcode.empty() || !label.empty();
}


// =============================================================================
// SIC 組譯器類別
// =============================================================================

/**
 * @class Assembler
 * @brief SIC 雙通道組譯器主類別
 *
 * @details
 * 此類別實作完整的 SIC 組譯器功能：
 *
 * ## 組譯流程
 *
 * ### Pass 1 (第一階段)
 * 1. 讀取 START 指令，設定程式名稱和起始位址
 * 2. 初始化位址計數器 (LOCCTR)
 * 3. 掃描每一行：
 *    - 如果有標籤，將其加入符號表
 *    - 根據指令類型更新 LOCCTR
 * 4. 讀取 END 指令，計算程式長度
 *
 * ### Pass 2 (第二階段)
 * 1. 根據符號表解析所有符號參考
 * 2. 產生每個指令的目的碼
 * 3. 生成組譯列表和目的程式
 *
 * ## 使用範例
 * @code
 * Assembler assembler;
 * assembler.assemble("Figure2.1.txt");
 * @endcode
 */
class Assembler {
private:
    std::map<std::string, int> symbolTable;   ///< 符號表：符號名稱 -> 位址
    std::vector<SourceLine> intermediate;      ///< 中間檔案：儲存 Pass 1 的結果
    std::string programName;                   ///< 程式名稱
    int startAddress;                          ///< 程式起始位址
    int programLength;                         ///< 程式長度
    int firstExecAddress;                      ///< 第一個執行指令的位址
    int lineNumber;                            ///< 當前行號

public:
    /**
     * @brief 建構函數
     *
     * @details 初始化組譯器的所有成員變數
     */
    Assembler() : startAddress(0), programLength(0),
                  firstExecAddress(0), lineNumber(5) {}

    /**
     * @brief Pass 1: 建立符號表
     *
     * @param lines 原始程式碼行的向量
     *
     * @details
     * Pass 1 的主要工作：
     * 1. 處理 START 指令，設定程式名稱和起始位址
     * 2. 維護位址計數器 (LOCCTR)
     * 3. 建立符號表 (將每個標籤對應到其位址)
     * 4. 將每行的資訊儲存到中間檔案
     * 5. 處理 END 指令，計算程式長度
     *
     * 位址計算規則：
     * - 機器指令: +3 bytes
     * - WORD: +3 bytes
     * - RESW n: +3*n bytes
     * - RESB n: +n bytes
     * - BYTE: 依內容長度
     */
    void pass1(const std::vector<std::string>& lines) {
        int locctr = 0;

        for (const auto& line : lines) {
            std::string label, opcode, operand;

            if (!parseLine(line, label, opcode, operand)) {
                continue;
            }

            // 處理 START 指令
            if (opcode == "START") {
                programName = label.empty() ? "PROG" : label;
                startAddress = operand.empty() ? 0 : std::stoi(operand, nullptr, 16);
                locctr = startAddress;

                SourceLine srcLine;
                srcLine.lineNumber = lineNumber;
                srcLine.location = locctr;
                srcLine.hasLocation = true;
                srcLine.label = label;
                srcLine.opcode = opcode;
                srcLine.operand = operand;
                intermediate.push_back(srcLine);

                lineNumber += 5;
                continue;
            }

            // 處理 END 指令
            if (opcode == "END") {
                programLength = locctr - startAddress;
                if (!operand.empty() && symbolTable.find(operand) != symbolTable.end()) {
                    firstExecAddress = symbolTable[operand];
                } else {
                    firstExecAddress = startAddress;
                }

                SourceLine srcLine;
                srcLine.lineNumber = lineNumber;
                srcLine.hasLocation = false;
                srcLine.label = label;
                srcLine.opcode = opcode;
                srcLine.operand = operand;
                intermediate.push_back(srcLine);
                break;
            }

            // 處理註解
            if (opcode == ".") {
                SourceLine srcLine;
                srcLine.lineNumber = lineNumber;
                srcLine.hasLocation = false;
                srcLine.opcode = ".";
                srcLine.operand = operand;
                intermediate.push_back(srcLine);
                lineNumber += 5;
                continue;
            }

            int currentLoc = locctr;

            // 將標籤加入符號表
            if (!label.empty()) {
                if (symbolTable.find(label) != symbolTable.end()) {
                    std::cerr << "Error: Duplicate symbol '" << label << "'" << std::endl;
                } else {
                    symbolTable[label] = locctr;
                }
            }

            // 計算指令長度並更新 LOCCTR
            int instLength = 0;
            if (OPTAB.find(opcode) != OPTAB.end()) {
                instLength = SIC_INSTRUCTION_LENGTH;
            } else if (opcode == "WORD") {
                instLength = WORD_LENGTH;
            } else if (opcode == "RESW") {
                instLength = WORD_LENGTH * std::stoi(operand);
            } else if (opcode == "RESB") {
                instLength = std::stoi(operand);
            } else if (opcode == "BYTE") {
                instLength = getByteLength(operand);
            }

            SourceLine srcLine;
            srcLine.lineNumber = lineNumber;
            srcLine.location = currentLoc;
            srcLine.hasLocation = true;
            srcLine.label = label;
            srcLine.opcode = opcode;
            srcLine.operand = operand;
            intermediate.push_back(srcLine);

            locctr += instLength;
            lineNumber += 5;
        }
    }

    /**
     * @brief Pass 2: 產生目的碼
     *
     * @details
     * Pass 2 的主要工作：
     * 1. 遍歷中間檔案中的每一行
     * 2. 根據操作碼類型產生對應的目的碼：
     *    - 機器指令: opcode + address (處理索引定址)
     *    - WORD: 3-byte 整數值
     *    - BYTE: 字元或十六進位常數
     *    - RESW/RESB: 不產生目的碼
     * 3. 將目的碼儲存到對應的 SourceLine 結構中
     *
     * 目的碼格式 (SIC):
     * @code
     * | 8 bits  | 1 bit | 15 bits |
     * | Opcode  |   X   | Address |
     * @endcode
     *
     * 當使用索引定址時，X 位元設為 1
     */
    void pass2() {
        for (auto& item : intermediate) {
            const std::string& opcode = item.opcode;
            std::string operand = item.operand;

            // 不產生目的碼的指令
            if (opcode == "." || opcode == "START" || opcode == "END" ||
                opcode == "RESW" || opcode == "RESB") {
                continue;
            }

            // WORD 指令
            if (opcode == "WORD") {
                int value = std::stoi(operand);
                item.objectCode = toHex(value & 0xFFFFFF, 6);
                continue;
            }

            // BYTE 指令
            if (opcode == "BYTE") {
                item.objectCode = getByteValue(operand);
                continue;
            }

            // 機器指令
            auto it = OPTAB.find(opcode);
            if (it != OPTAB.end()) {
                int op = it->second;
                int address = 0;
                bool indexed = false;

                if (!operand.empty()) {
                    // 檢查索引定址
                    size_t commaPos = operand.find(",X");
                    if (commaPos != std::string::npos) {
                        indexed = true;
                        operand = trim(operand.substr(0, commaPos));
                    }

                    // 查詢符號表
                    auto symIt = symbolTable.find(operand);
                    if (symIt != symbolTable.end()) {
                        address = symIt->second;
                    } else if (std::all_of(operand.begin(), operand.end(), ::isdigit)) {
                        address = std::stoi(operand);
                    }
                }

                // 設定索引位元
                if (indexed) {
                    address |= INDEXED_FLAG;
                }

                // 組合目的碼: opcode (2 hex) + address (4 hex)
                item.objectCode = toHex(op, 2) + toHex(address, 4);
            }
        }
    }

    /**
     * @brief 產生組譯列表
     *
     * @return 組譯列表字串
     *
     * @details
     * 組譯列表格式 (Figure 2.2):
     * @code
     * Line    Loc     Source statement            Object code
     *
     * 5       1000    COPY    START   1000
     * 10      1000    FIRST   STL     RETADR      141033
     * ...
     * @endcode
     *
     * 包含：
     * - 行號
     * - 位址 (十六進位)
     * - 原始程式碼 (標籤、操作碼、運算元)
     * - 目的碼 (十六進位)
     */
    std::string formatListing() {
        std::ostringstream oss;
        oss << "Line \tLoc \tSource statement \t\tObject code \n\n";

        for (const auto& item : intermediate) {
            std::string lineStr = std::to_string(item.lineNumber);
            std::string locStr = item.hasLocation ? toHex(item.location) : "";

            std::string source;
            if (item.opcode == ".") {
                source = ".\t" + item.operand;
            } else {
                source = item.label + " \t" + item.opcode + "\t " + item.operand;
            }

            oss << lineStr << " \t" << locStr << " \t" << source
                << " \t" << item.objectCode << "\n";
        }

        return oss.str();
    }

    /**
     * @brief 產生目的程式
     *
     * @return 目的程式字串
     *
     * @details
     * 目的程式格式 (Figure 2.3):
     *
     * ## H Record (Header)
     * @code
     * H | 程式名稱 (6 col) | 起始位址 (6 col) | 程式長度 (6 col)
     * @endcode
     *
     * ## T Record (Text)
     * @code
     * T | 起始位址 (6 col) | 長度 (2 col) | 目的碼 (最多 60 col)
     * @endcode
     * - 每個 T Record 最多包含 30 bytes 的目的碼
     * - 當遇到不連續的位址時，開始新的 T Record
     *
     * ## E Record (End)
     * @code
     * E | 第一個執行指令位址 (6 col)
     * @endcode
     */
    std::string generateObjectProgram() {
        std::ostringstream oss;

        // H Record
        std::string name = programName;
        if (name.length() < 6) {
            name += std::string(6 - name.length(), ' ');
        }
        // 根據 Figure 2.3 格式: H + name + 空格 + 起始位址 + 長度
        oss << "H" << programName << " " << toHex(startAddress, 6)
            << toHex(programLength, 6) << "\n\n";

        // 收集有目的碼的項目
        std::vector<std::pair<int, std::string>> codeItems;
        for (const auto& item : intermediate) {
            if (!item.objectCode.empty() && item.hasLocation) {
                codeItems.push_back({item.location, item.objectCode});
            }
        }

        // 產生 T Records
        size_t i = 0;
        while (i < codeItems.size()) {
            int recordStart = codeItems[i].first;
            std::string currentRecord;
            int expectedNext = recordStart;

            while (i < codeItems.size()) {
                int loc = codeItems[i].first;
                const std::string& objCode = codeItems[i].second;
                int codeLen = static_cast<int>(objCode.length() / 2);

                // 檢查是否連續
                if (loc != expectedNext) break;

                // 檢查是否超過最大長度
                if (static_cast<int>(currentRecord.length() / 2 + codeLen) > MAX_RECORD_LENGTH) break;

                currentRecord += objCode;
                expectedNext = loc + codeLen;
                i++;
            }

            if (!currentRecord.empty()) {
                int recordLen = static_cast<int>(currentRecord.length() / 2);
                oss << "T" << toHex(recordStart, 6) << toHex(recordLen, 2)
                    << currentRecord << "\n";
            }
        }

        oss << "\nE" << toHex(firstExecAddress, 6) << "\n";

        return oss.str();
    }

    /**
     * @brief 列印符號表
     *
     * @details 輸出格式化的符號表，用於除錯和驗證
     */
    void printSymbolTable() {
        std::cout << "=== Symbol Table ===" << std::endl;

        // 按位址排序輸出
        std::vector<std::pair<std::string, int>> sorted(
            symbolTable.begin(), symbolTable.end());
        std::sort(sorted.begin(), sorted.end(),
            [](const auto& a, const auto& b) { return a.second < b.second; });

        for (const auto& [sym, addr] : sorted) {
            std::cout << "  " << sym << ": " << toHex(addr, 4) << std::endl;
        }
        std::cout << std::endl;
    }

    /**
     * @brief 執行完整的組譯流程
     *
     * @param inputFile 輸入檔案路徑
     *
     * @details
     * 執行步驟：
     * 1. 讀取輸入檔案
     * 2. 執行 Pass 1 (建立符號表)
     * 3. 輸出符號表
     * 4. 執行 Pass 2 (產生目的碼)
     * 5. 產生並輸出組譯列表
     * 6. 產生並輸出目的程式
     * 7. 寫入輸出檔案
     */
    void assemble(const std::string& inputFile) {
        // 讀取輸入檔案
        std::ifstream inFile(inputFile);
        if (!inFile) {
            std::cerr << "Error: Cannot open input file: " << inputFile << std::endl;
            return;
        }

        std::vector<std::string> lines;
        std::string line;
        while (std::getline(inFile, line)) {
            lines.push_back(line);
        }
        inFile.close();

        std::cout << "Assembling " << inputFile << "..." << std::endl << std::endl;

        // Pass 1
        pass1(lines);

        // 輸出符號表
        printSymbolTable();

        // Pass 2
        pass2();

        // 產生組譯列表
        std::string listing = formatListing();
        std::cout << "=== Assembly Listing ===" << std::endl;
        std::cout << listing << std::endl;

        // 產生目的程式
        std::string objectProgram = generateObjectProgram();
        std::cout << "=== Object Program ===" << std::endl;
        std::cout << objectProgram << std::endl;

        // 寫入輸出檔案
        std::ofstream listingFile("output_listing.txt");
        listingFile << listing;
        listingFile.close();

        std::ofstream objectFile("output_object.txt");
        objectFile << objectProgram;
        objectFile.close();

        std::cout << "Output written to output_listing.txt and output_object.txt" << std::endl;
    }
};

} // namespace SICAssembler


/**
 * @brief 主程式入口點
 *
 * @param argc 命令列參數數量
 * @param argv 命令列參數陣列
 * @return 程式結束狀態碼
 *
 * @details
 * 使用方式：
 * @code
 * ./assembler_sic [input_file]
 * @endcode
 *
 * 如果沒有指定輸入檔案，預設使用 "Figure2.1.txt"
 */
int main(int argc, char* argv[]) {
    std::string inputFile = "Figure2.1.txt";

    if (argc > 1) {
        inputFile = argv[1];
    }

    SICAssembler::Assembler assembler;
    assembler.assemble(inputFile);

    return 0;
}
