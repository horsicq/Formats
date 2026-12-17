/* Copyright (c) 2017-2026 hors<horsicq@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include "xelf.h"

// Clamp an (offset, size) region to the device size: returns 0 when the offset is outside the device.
static qint64 _xelfClampSize(qint64 nOffset, qint64 nSize, qint64 nTotalSize)
{
    qint64 nResult = 0;

    if ((nOffset >= 0) && (nSize > 0) && (nTotalSize > 0) && (nOffset < nTotalSize)) {
        nResult = qMin(nSize, nTotalSize - nOffset);
    }

    return nResult;
}

static quint32 _xelfGetU32(const uchar *pData, bool bIsBigEndian)
{
    return bIsBigEndian ? qFromBigEndian<quint32>(pData) : qFromLittleEndian<quint32>(pData);
}

static quint64 _xelfGetU64(const uchar *pData, bool bIsBigEndian)
{
    return bIsBigEndian ? qFromBigEndian<quint64>(pData) : qFromLittleEndian<quint64>(pData);
}

// Section header tables are read with one device read and decoded in memory (same values as _readElf*_Shdr)
static XELF_DEF::Elf32_Shdr _xelfDecodeElf32_Shdr(const uchar *pData, bool bIsBigEndian)
{
    XELF_DEF::Elf32_Shdr result = {};

    result.sh_name = _xelfGetU32(pData + 0, bIsBigEndian);
    result.sh_type = _xelfGetU32(pData + 4, bIsBigEndian);
    result.sh_flags = _xelfGetU32(pData + 8, bIsBigEndian);
    result.sh_addr = _xelfGetU32(pData + 12, bIsBigEndian);
    result.sh_offset = _xelfGetU32(pData + 16, bIsBigEndian);
    result.sh_size = _xelfGetU32(pData + 20, bIsBigEndian);
    result.sh_link = _xelfGetU32(pData + 24, bIsBigEndian);
    result.sh_info = _xelfGetU32(pData + 28, bIsBigEndian);
    result.sh_addralign = _xelfGetU32(pData + 32, bIsBigEndian);
    result.sh_entsize = _xelfGetU32(pData + 36, bIsBigEndian);

    return result;
}

static XELF_DEF::Elf64_Shdr _xelfDecodeElf64_Shdr(const uchar *pData, bool bIsBigEndian)
{
    XELF_DEF::Elf64_Shdr result = {};

    result.sh_name = _xelfGetU32(pData + 0, bIsBigEndian);
    result.sh_type = _xelfGetU32(pData + 4, bIsBigEndian);
    result.sh_flags = _xelfGetU64(pData + 8, bIsBigEndian);
    result.sh_addr = _xelfGetU64(pData + 16, bIsBigEndian);
    result.sh_offset = _xelfGetU64(pData + 24, bIsBigEndian);
    result.sh_size = _xelfGetU64(pData + 32, bIsBigEndian);
    result.sh_link = _xelfGetU32(pData + 40, bIsBigEndian);
    result.sh_info = _xelfGetU32(pData + 44, bIsBigEndian);
    result.sh_addralign = _xelfGetU64(pData + 48, bIsBigEndian);
    result.sh_entsize = _xelfGetU64(pData + 56, bIsBigEndian);

    return result;
}

// clang-format off
XBinary::XIDSTRING _TABLE_XELF_Types[] = {
    {0,      "NONE"},
    {1,      "REL"},
    {2,      "EXEC"},
    {3,      "DYN"},
    {4,      "CORE"},
    {5,      "NUM"},
    {0xff00, "LOPROC"},
    {0xffff, "HIPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_Machines[] = {
    {0,      "NONE"},
    {1,      "M32"},
    {2,      "SPARC"},
    {3,      "386"},
    {4,      "68K"},
    {5,      "88K"},
    {6,      "486"},
    {7,      "860"},
    {8,      "MIPS"},
    {9,      "S370"},
    {10,     "MIPS_RS3_LE"},
    {11,     "RS6000"},
    {15,     "PARISC"},
    {16,     "nCUBE"},
    {17,     "VPP500"},
    {18,     "SPARC32PLUS"},
    {19,     "960"},
    {20,     "PPC"},
    {21,     "PPC64"},
    {22,     "S390"},
    {23,     "SPU"},
    {36,     "V800"},
    {37,     "FR20"},
    {38,     "RH32"},
    {39,     "RCE"},
    {40,     "ARM"},
    {41,     "ALPHA"},
    {42,     "SH"},
    {43,     "SPARCV9"},
    {44,     "TRICORE"},
    {45,     "ARC"},
    {46,     "H8_300"},
    {47,     "H8_300H"},
    {48,     "H8S"},
    {49,     "H8_500"},
    {50,     "IA_64"},
    {51,     "MIPS_X"},
    {52,     "COLDFIRE"},
    {53,     "68HC12"},
    {54,     "MMA"},
    {55,     "PCP"},
    {56,     "NCPU"},
    {57,     "NDR1"},
    {58,     "STARCORE"},
    {59,     "ME16"},
    {60,     "ST100"},
    {61,     "TINYJ"},
    {62,     "AMD64"},
    {63,     "PDSP"},
    {66,     "FX66"},
    {67,     "ST9PLUS"},
    {68,     "ST7"},
    {69,     "68HC16"},
    {70,     "68HC11"},
    {71,     "68HC08"},
    {72,     "68HC05"},
    {73,     "SVX"},
    {74,     "ST19"},
    {75,     "VAX"},
    {76,     "CRIS"},
    {77,     "JAVELIN"},
    {78,     "FIREPATH"},
    {79,     "ZSP"},
    {80,     "MMIX"},
    {81,     "HUANY"},
    {82,     "PRISM"},
    {83,     "AVR"},
    {84,     "FR30"},
    {85,     "D10V"},
    {86,     "D30V"},
    {87,     "V850"},
    {88,     "M32R"},
    {89,     "MN10300"},
    {90,     "MN10200"},
    {91,     "PJ"},
    {92,     "OPENRISC"},
    {93,     "ARC_A5"},
    {94,     "XTENSA"},
    {95,     "VIDEOCORE"},
    {96,     "TMM_GPP"},
    {97,     "NS32K"},
    {98,     "TPC"},
    {99,     "SNP1K"},
    {100,    "ST200"},
    {101,    "IP2K"},
    {102,    "MAX"},
    {103,    "CR"},
    {104,    "F2MC16"},
    {105,    "MSP430"},
    {106,    "BLACKFIN"},
    {107,    "SE_C33"},
    {108,    "SEP"},
    {109,    "ARCA"},
    {110,    "UNICORE"},
    {111,    "EXCESS"},
    {112,    "DXP"},
    {113,    "ALTERA_NIOS2"},
    {114,    "CRX"},
    {115,    "XGATE"},
    {116,    "C166"},
    {117,    "M16C"},
    {118,    "DSPIC30F"},
    {119,    "CE"},
    {120,    "M32C"},
    {140,    "TI_C6000"},
    {183,    "AARCH64"},
    {243,    "RISC_V"},
    {258,    "LOONGARCH"},
    {0x5441, "FRV"},
    {0x18ad, "AVR32"},
    {0x9026, "ALPHA"},
    {0x9080, "CYGNUS_V850"},
    {0x9041, "CYGNUS_M32R"},
    {0xA390, "S390_OLD"},
    {0xbeef, "CYGNUS_MN10300"},
};

XBinary::XIDSTRING _TABLE_XELF_Versions[] = {
    {1, "CURRENT"},
};

XBinary::XIDSTRING _TABLE_XELF_IndentMag[] = {
    {0x464C457F, "ELFMAG"},
};

XBinary::XIDSTRING _TABLE_XELF_IndentClasses[] = {
    {0, "NONE"},
    {1, "32"},
    {2, "64"},
};

XBinary::XIDSTRING _TABLE_XELF_IndentDatas[] = {
    {0, "NONE"},
    {1, "2LSB"},
    {2, "2MSB"},
};

XBinary::XIDSTRING _TABLE_XELF_IndentOsabis[] = {
    {0,   "SYSV"},
    {1,   "HPUX"},
    {2,   "NETBSD"},
    {3,   "LINUX"},
    {4,   "HURD"},
    {5,   "86OPEN"},
    {6,   "SOLARIS"},
    {7,   "AIX"},
    {8,   "IRIX"},
    {9,   "FREEBSD"},
    {10,  "TRU64"},
    {11,  "MODESTO"},
    {12,  "OPENBSD"},
    {13,  "OPENVMS"},
    {14,  "NSK"},
    {15,  "AROS"},
    {16,  "FENIXOS"},
    {17,  "CLOUDABI"},
    {18,  "OPENVOS"},
    {64,  "ARM_AEABI"},
    {97,  "ARM"},
    {255, "STANDALONE"},
};

XBinary::XIDSTRING _TABLE_XELF_SectionTypes[] = {
    {0,          "NULL"},
    {1,          "PROGBITS"},
    {2,          "SYMTAB"},
    {3,          "STRTAB"},
    {4,          "RELA"},
    {5,          "HASH"},
    {6,          "DYNAMIC"},
    {7,          "NOTE"},
    {8,          "NOBITS"},
    {9,          "REL"},
    {10,         "SHLIB"},
    {11,         "DYNSYM"},
    {14,         "INIT_ARRAY"},
    {15,         "FINI_ARRAY"},
    {16,         "PREINIT_ARRAY"},
    {17,         "GROUP"},
    {18,         "SYMTAB_SHNDX"},
    {19,         "NUM"},
    {0x60000000, "LOOS"},
    {0x6ffffff5, "GNU_ATTRIBUTES"},
    {0x6ffffff6, "GNU_HASH"},
    {0x6ffffffa, "SUNW_move"},
    {0x6ffffffc, "SUNW_syminfo"},
    {0x6ffffffd, "GNU_verdef"},
    {0x6ffffffe, "GNU_verneed"},
    {0x6fffffff, "GNU_versym"},
    {0x70000000, "LOPROC"},
    {0x7fffffff, "HIPROC"},
    {0x80000000, "LOUSER"},
    {0xffffffff, "HIUSER"},
};

XBinary::XIDSTRING _TABLE_XELF_SectionTypes_ARM[] = {
    {0x70000001, "ARM_EXIDX"},
    {0x70000002, "ARM_PREEMPTMAP"},
    {0x70000003, "ARM_ATTRIBUTES"},
    {0x70000004, "ARM_DEBUGOVERLAY"},
    {0x70000005, "ARM_OVERLAYSECTION"},
};

XBinary::XIDSTRING _TABLE_XELF_SectionTypes_MIPS[] = {
    {0x70000001, "MIPS_MSYM"},
    {0x70000002, "MIPS_CONFLICT"},
    {0x70000003, "MIPS_GPTAB"},
    {0x70000004, "MIPS_UCODE"},
    {0x70000005, "MIPS_DEBUG"},
    {0x70000006, "MIPS_REGINFO"},
    {0x70000007, "MIPS_PACKAGE"},
    {0x70000008, "MIPS_PACKSYM"},
    {0x70000009, "MIPS_RELD"},
    {0x7000000b, "MIPS_IFACE"},
    {0x7000000c, "MIPS_CONTENT"},
    {0x7000000d, "MIPS_OPTIONS"},
    {0x70000010, "MIPS_SHDR"},
    {0x70000011, "MIPS_FDESC"},
    {0x70000012, "MIPS_EXTSYM"},
    {0x70000013, "MIPS_DENSE"},
    {0x70000014, "MIPS_PDESC"},
    {0x70000015, "MIPS_LOCSYM"},
    {0x70000016, "MIPS_AUXSYM"},
    {0x70000017, "MIPS_OPTSYM"},
    {0x70000018, "MIPS_LOCSTR"},
    {0x70000019, "MIPS_LINE"},
    {0x7000001a, "MIPS_RFDESC"},
    {0x7000001b, "MIPS_DELTASYM"},
    {0x7000001c, "MIPS_DELTAINST"},
    {0x7000001d, "MIPS_DELTACLASS"},
    {0x7000001e, "MIPS_DWARF"},
    {0x7000001f, "MIPS_DELTADECL"},
    {0x70000020, "MIPS_SYMBOL_LIB"},
    {0x70000021, "MIPS_EVENTS"},
    {0x70000022, "MIPS_TRANSLATE"},
    {0x70000023, "MIPS_PIXIE"},
    {0x70000024, "MIPS_XLATE"},
    {0x70000025, "MIPS_XLATE_DEBUG"},
    {0x70000026, "MIPS_WHIRL"},
    {0x70000027, "MIPS_EH_REGION"},
    {0x70000028, "MIPS_XLATE_OLD"},
    {0x70000029, "MIPS_PDR_EXCEPTION"},
    {0x7000002a, "MIPS_ABIFLAGS"},
    {0x7000002b, "MIPS_XHASH"},
};

XBinary::XIDSTRING _TABLE_XELF_SectionTypes_AMD64[] = {
    {0x70000001, "AMD64_UNWIND"},
};

XBinary::XIDSTRING _TABLE_XELF_SectionFlags[] = {
    {0x00000001, "WRITE"},
    {0x00000002, "ALLOC"},
    {0x00000004, "EXECINSTR"},
    {0x00000010, "MERGE"},
    {0x00000020, "STRINGS"},
    {0x00000040, "INFO_LINK"},
    {0x00000080, "LINK_ORDER"},
    {0x00000100, "OS_NONCONFORMING"},
    {0x00000200, "GROUP"},
    {0x00000400, "TLS"},
    {0x00000800, "COMPRESSED"},
    {0x0ff00000, "MASKOS"},
    {0xf0000000, "MASKPROC"},
    {0x40000000, "ORDERED"},
    {0x80000000, "EXCLUDE"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_Base[] = {
    {0,          "NULL"},
    {1,          "LOAD"},
    {2,          "DYNAMIC"},
    {3,          "INTERP"},
    {4,          "NOTE"},
    {5,          "SHLIB"},
    {6,          "PHDR"},
    {7,          "TLS"},
    {8,          "NUM"},
    {0x60000000, "LOOS"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_Solaris[] = {
    {0x6464e550, "SUNW_UNWIND"},
    {0x6474e550, "SUNW_EH_FRAME"},
    {0x6ffffffa, "SUNWBSS"},
    {0x6ffffffb, "SUNWSTACK"},
    {0x6ffffffc, "SUNWDTRACE"},
    {0x6ffffffd, "SUNWCAP"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_GNU[] = {
    {0x6474e550, "GNU_EH_FRAME"},
    {0x6474e551, "GNU_STACK"},
    {0x6474e552, "GNU_RELRO"},
    {0x6474e553, "GNU_PROPERTY"},
    {0x65041580, "PAX_FLAGS"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_OpenBSD[] = {
    {0x65A3DBE6, "OPENBSD_RANDOMIZE"},
    {0x65A3DBE7, "OPENBSD_WXNEEDED"},
    {0x65A41BE6, "OPENBSD_BOOTDATA"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_Cont[] = {
    {0x6ffffffa, "LOSUNW"},
    {0x6fffffff, "HIOS"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_ARM[] = {
    {0x70000001, "ARM_EXIDX"},
    {0x70000002, "ARM_PREEMPTMAP"},
    {0x70000003, "ARM_ATTRIBUTES"},
    {0x70000004, "ARM_DEBUGOVERLAY"},
    {0x70000005, "ARM_OVERLAYSECTION"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_MIPS[] = {
    {0x70000000, "MIPS_REGINFO"},
    {0x70000001, "MIPS_RTPROC"},
    {0x70000002, "MIPS_OPTIONS"},
    {0x70000003, "MIPS_ABIFLAGS"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_AARCH64[] = {
    {0x70000000, "AARCH64_ARCHEXT"},
    {0x70000001, "AARCH64_UNWIND"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_S390[] = {
    {0x70000000, "S390_PGSTE"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_LOPROC[] = {
    {0x70000000, "LOPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramTypes_Tail[] = {
    {0x7fffffff, "HIPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_ProgramFlags[] = {
    {0x00000001, "X"},
    {0x00000002, "W"},
    {0x00000004, "R"},
    {0x0ff00000, "MASKOS"},
    {0xf0000000, "MASKPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Base[] = {
    {0,          "NULL"},
    {1,          "NEEDED"},
    {2,          "PLTRELSZ"},
    {3,          "PLTGOT"},
    {4,          "HASH"},
    {5,          "STRTAB"},
    {6,          "SYMTAB"},
    {7,          "RELA"},
    {8,          "RELASZ"},
    {9,          "RELAENT"},
    {10,         "STRSZ"},
    {11,         "SYMENT"},
    {12,         "INIT"},
    {13,         "FINI"},
    {14,         "SONAME"},
    {15,         "RPATH"},
    {16,         "SYMBOLIC"},
    {17,         "REL"},
    {18,         "RELSZ"},
    {19,         "RELENT"},
    {20,         "PLTREL"},
    {21,         "DEBUG"},
    {22,         "TEXTREL"},
    {23,         "JMPREL"},
    {24,         "BIND_NOW"},
    {25,         "INIT_ARRAY"},
    {26,         "FINI_ARRAY"},
    {27,         "INIT_ARRAYSZ"},
    {28,         "FINI_ARRAYSZ"},
    {29,         "RUNPATH"},
    {30,         "FLAGS"},
    {32,         "PREINIT_ARRAY"},
    {33,         "PREINIT_ARRAYSZ"},
    {34,         "NUM"},
    {0x6000000d, "LOOS"},
    {0x6000000e, "SUNW_RTLDINF"},
    {0x6ffff000, "HIOS"},
    {0x6ffffd00, "VALRNGLO"},
    {0x6ffffdf8, "CHECKSUM"},
    {0x6ffffdf9, "PLTPADSZ"},
    {0x6ffffdfa, "MOVEENT"},
    {0x6ffffdfb, "MOVESZ"},
    {0x6ffffdfc, "FEATURE_1"},
    {0x6ffffdfd, "POSFLAG_1"},
    {0x6ffffdfe, "SYMINSZ"},
    {0x6ffffdff, "SYMINENT"},
    {0x6ffffdff, "VALRNGHI"},
    {0x6ffffe00, "ADDRRNGLO"},
    {0x6ffffef5, "GNU_HASH"},
    {0x6ffffefa, "CONFIG"},
    {0x6ffffefb, "DEPAUDIT"},
    {0x6ffffefc, "AUDIT"},
    {0x6ffffefd, "PLTPAD"},
    {0x6ffffefe, "MOVETAB"},
    {0x6ffffeff, "SYMINFO"},
    {0x6ffffeff, "ADDRRNGHI"},
    {0x6ffffff0, "VERSYM"},
    {0x6ffffff9, "RELACOUNT"},
    {0x6ffffffa, "RELCOUNT"},
    {0x6ffffffb, "FLAGS_1"},
    {0x6ffffffc, "VERDEF"},
    {0x6ffffffd, "VERDEFNUM"},
    {0x6ffffffe, "VERNEED"},
    {0x6fffffff, "VERNEEDNUM"},
    {0x70000000, "LOPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_MIPS[] = {
    {0x70000001, "MIPS_RLD_VERSION"},
    {0x70000002, "MIPS_TIME_STAMP"},
    {0x70000003, "MIPS_ICHECKSUM"},
    {0x70000004, "MIPS_IVERSION"},
    {0x70000005, "MIPS_FLAGS"},
    {0x70000006, "MIPS_BASE_ADDRESS"},
    {0x70000008, "MIPS_CONFLICT"},
    {0x70000009, "MIPS_LIBLIST"},
    {0x7000000a, "MIPS_LOCAL_GOTNO"},
    {0x7000000b, "MIPS_CONFLICTNO"},
    {0x70000010, "MIPS_LIBLISTNO"},
    {0x70000011, "MIPS_SYMTABNO"},
    {0x70000012, "MIPS_UNREFEXTNO"},
    {0x70000013, "MIPS_GOTSYM"},
    {0x70000014, "MIPS_HIPAGENO"},
    {0x70000016, "MIPS_RLD_MAP"},
    {0x70000017, "MIPS_DELTA_CLASS"},
    {0x70000018, "MIPS_DELTA_CLASS_NO"},
    {0x70000019, "MIPS_DELTA_INSTANCE"},
    {0x7000001A, "MIPS_DELTA_INSTANCE_NO"},
    {0x7000001B, "MIPS_DELTA_RELOC"},
    {0x7000001C, "MIPS_DELTA_RELOC_NO"},
    {0x7000001D, "MIPS_DELTA_SYM"},
    {0x7000001E, "MIPS_DELTA_SYM_NO"},
    {0x70000020, "MIPS_DELTA_CLASSSYM"},
    {0x70000021, "MIPS_DELTA_CLASSSYM_NO"},
    {0x70000022, "MIPS_CXX_FLAGS"},
    {0x70000023, "MIPS_PIXIE_INIT"},
    {0x70000024, "MIPS_SYMBOL_LIB"},
    {0x70000025, "MIPS_LOCALPAGE_GOTIDX"},
    {0x70000026, "MIPS_LOCAL_GOTIDX"},
    {0x70000027, "MIPS_HIDDEN_GOTIDX"},
    {0x70000028, "MIPS_PROTECTED_GOTIDX"},
    {0x70000029, "MIPS_OPTIONS"},
    {0x7000002A, "MIPS_INTERFACE"},
    {0x7000002B, "MIPS_DYNSTR_ALIGN"},
    {0x7000002C, "MIPS_INTERFACE_SIZE"},
    {0x7000002D, "MIPS_RLD_TEXT_RESOLVE_ADDR"},
    {0x7000002E, "MIPS_PERF_SUFFIX"},
    {0x7000002F, "MIPS_COMPACT_SIZE"},
    {0x70000030, "MIPS_GP_VALUE"},
    {0x70000031, "MIPS_AUX_DYNAMIC"},
    {0x70000032, "MIPS_PLTGOT"},
    {0x70000033, "MIPS_RLD_OBJ_UPDATE"},
    {0x70000034, "MIPS_RWPLT"},
    {0x70000035, "MIPS_RLD_VERSION"},
    {0x36,       "MIPS_NUM"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_SPARC[] = {
    {0x70000001, "SPARC_REGISTER"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Tail[] = {
    {0x7ffffffd, "AUXILIARY"},
    {0x7ffffffe, "USED"},
    {0x7fffffff, "HIPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_x86[] = {
    {0,  "386_NONE"},
    {1,  "386_32"},
    {2,  "386_PC32"},
    {3,  "386_GOT32"},
    {4,  "386_PLT32"},
    {5,  "386_COPY"},
    {6,  "386_GLOB_DAT"},
    {7,  "386_JMP_SLOT"},
    {8,  "386_RELATIVE"},
    {9,  "386_GOTOFF"},
    {10, "386_GOTPC"},
    {11, "386_32PLT"},
    {20, "386_16"},
    {21, "386_PC16"},
    {22, "386_8"},
    {23, "386_PC8"},
    {38, "386_SIZE32"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_x64[] = {
    {0,  "X86_64_NONE"},
    {1,  "X86_64_64"},
    {2,  "386_PC32"},
    {3,  "386_GOT32"},
    {4,  "X86_64_PLT32"},
    {5,  "X86_64_COPY"},
    {6,  "X86_64_GLOB_DAT"},
    {7,  "X86_64_JMP_SLOT"},
    {8,  "X86_64_RELATIVE"},
    {9,  "X86_64_GOTPCREL"},
    {10, "X86_64_32"},
    {11, "X86_64_32S"},
    {12, "X86_64_16"},
    {13, "X86_64_PC16"},
    {14, "X86_64_8"},
    {15, "X86_64_PC8"},
    {24, "X86_64_PC64"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_SPARC[] = {
    {0,  "SPARC_NONE"},
    {1,  "SPARC_8"},
    {2,  "SPARC_16"},
    {3,  "SPARC_32"},
    {4,  "SPARC_DISP8"},
    {5,  "SPARC_DISP16"},
    {6,  "SPARC_DISP32"},
    {7,  "SPARC_WDISP30"},
    {8,  "SPARC_WDISP22"},
    {9,  "SPARC_HI22"},
    {10, "SPARC_22"},
    {11, "SPARC_13"},
    {12, "SPARC_LO10"},
    {13, "SPARC_GOT10"},
    {14, "SPARC_GOT13"},
    {15, "SPARC_GOT22"},
    {16, "SPARC_PC10"},
    {17, "SPARC_PC22"},
    {18, "SPARC_WPLT30"},
    {19, "SPARC_COPY"},
    {20, "SPARC_GLOB_DAT"},
    {21, "SPARC_JMP_SLOT"},
    {22, "SPARC_RELATIVE"},
    {23, "SPARC_UA32"},
    {24, "SPARC_PLT32"},
    {25, "SPARC_HIPLT22"},
    {26, "SPARC_LOPLT10"},
    {27, "SPARC_PCPLT32"},
    {28, "SPARC_PCPLT22"},
    {29, "SPARC_PCPLT10"},
    {30, "SPARC_10"},
    {31, "SPARC_11"},
    {32, "SPARC_64"},
    {33, "SPARC_OLO10"},
    {34, "SPARC_HH22"},
    {35, "SPARC_HM10"},
    {36, "SPARC_LM22"},
    {37, "SPARC_PC_HH22"},
    {38, "SPARC_PC_HM10"},
    {39, "SPARC_PC_LM22"},
    {40, "SPARC_WDISP16"},
    {41, "SPARC_WDISP19"},
    {43, "SPARC_7"},
    {44, "SPARC_5"},
    {45, "SPARC_6"},
    {46, "SPARC_DISP64"},
    {47, "SPARC_PLT64"},
    {48, "SPARC_HIX22"},
    {49, "SPARC_LOX10"},
    {50, "SPARC_H44"},
    {51, "SPARC_M44"},
    {52, "SPARC_L44"},
    {53, "SPARC_REGISTER"},
    {54, "SPARC_UA64"},
    {55, "SPARC_UA16"},
    {80, "SPARC_GOTDATA_HIX22"},
    {81, "SPARC_GOTDATA_LOX10"},
    {82, "SPARC_GOTDATA_OP_HIX22"},
    {83, "SPARC_GOTDATA_OP_LOX10"},
    {84, "SPARC_GOTDATA_OP"},
    {85, "SPARC_SIZE32"},
    {87, "SPARC_SIZE64"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_MIPS[] = {
    {0,   "MIPS_NONE"},
    {1,   "MIPS_16"},
    {2,   "MIPS_32"},
    {3,   "MIPS_REL32"},
    {4,   "MIPS_26"},
    {5,   "MIPS_HI16"},
    {6,   "MIPS_LO16"},
    {7,   "MIPS_GPREL16"},
    {8,   "MIPS_LITERAL"},
    {9,   "MIPS_GOT16"},
    {10,  "MIPS_PC16"},
    {11,  "MIPS_CALL16"},
    {12,  "MIPS_GPREL32"},
    {16,  "MIPS_SHIFT5"},
    {17,  "MIPS_SHIFT6"},
    {18,  "MIPS_64"},
    {19,  "MIPS_GOT_DISP"},
    {20,  "MIPS_GOT_PAGE"},
    {21,  "MIPS_GOT_OFST"},
    {22,  "MIPS_GOT_HI16"},
    {23,  "MIPS_GOT_LO16"},
    {24,  "MIPS_SUB"},
    {25,  "MIPS_INSERT_A"},
    {26,  "MIPS_INSERT_B"},
    {27,  "MIPS_DELETE"},
    {28,  "MIPS_HIGHER"},
    {29,  "MIPS_HIGHEST"},
    {30,  "MIPS_CALL_HI16"},
    {31,  "MIPS_CALL_LO16"},
    {32,  "MIPS_SCN_DISP"},
    {33,  "MIPS_REL16"},
    {34,  "MIPS_ADD_IMMEDIATE"},
    {35,  "MIPS_PJUMP"},
    {36,  "MIPS_RELGOT"},
    {37,  "MIPS_JALR"},
    {38,  "MIPS_TLS_DTPMOD32"},
    {39,  "MIPS_TLS_DTPREL32"},
    {40,  "MIPS_TLS_DTPMOD64"},
    {41,  "MIPS_TLS_DTPREL64"},
    {42,  "MIPS_TLS_GD"},
    {43,  "MIPS_TLS_LDM"},
    {44,  "MIPS_TLS_DTPREL_HI16"},
    {45,  "MIPS_TLS_DTPREL_LO16"},
    {46,  "MIPS_TLS_GOTTPREL"},
    {47,  "MIPS_TLS_TPREL32"},
    {48,  "MIPS_TLS_TPREL64"},
    {49,  "MIPS_TLS_TPREL_HI16"},
    {50,  "MIPS_TLS_TPREL_LO16"},
    {51,  "MIPS_GLOB_DAT"},
    {126, "MIPS_COPY"},
    {127, "MIPS_JUMP_SLOT"},
};

XBinary::XIDSTRING _TABLE_XELF_StBinds[] = {
    {0,  "LOCAL"},
    {1,  "GLOBAL"},
    {2,  "WEAK"},
    {10, "LOOS"},
    {12, "HIOS"},
    {13, "LOPROC"},
    {15, "HIPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_StTypes[] = {
    {0,  "NOTYPE"},
    {1,  "OBJECT"},
    {2,  "FUNC"},
    {3,  "SECTION"},
    {4,  "FILE"},
    {5,  "COMMON"},
    {10, "LOOS"},
    {12, "HIOS"},
    {13, "LOPROC"},
    {15, "HIPROC"},
};

XBinary::XIDSTRING _TABLE_XELF_StVisibilities[] = {
    {0, "DEFAULT"},
    {1, "INTERNAL"},
    {2, "HIDDEN"},
    {3, "PROTECTED"},
};
// clang-format on

XELF::XELF(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress) : XBinary(pDevice, bIsImage, nModuleAddress)
{
}

XELF::~XELF()
{
}

bool XELF::isValid(PDSTRUCT *pPdStruct)
{
    Q_UNUSED(pPdStruct)

    bool bResult = false;

    if (getIdent_Magic() == XELF_DEF::S_ELFMAG) {
        quint8 nClass = getIdent_class();

        if ((nClass == XELF_DEF::S_ELFCLASS32) || (nClass == XELF_DEF::S_ELFCLASS64)) {
            bResult = true;
        }
    }

    return bResult;
}

bool XELF::isExecutable()
{
    return true;
}

bool XELF::isValid(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress, PDSTRUCT *pPdStruct)
{
    XELF xelf(pDevice, bIsImage, nModuleAddress);

    return xelf.isValid(pPdStruct);
}

XBinary::MODE XELF::getMode(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress)
{
    XELF xelf(pDevice, bIsImage, nModuleAddress);

    return xelf.getMode();
}

XBinary::ENDIAN XELF::getEndian()
{
    ENDIAN result = ENDIAN_UNKNOWN;

    quint8 nData = getIdent_data();

    if (nData == XELF_DEF::S_ELFDATA2LSB) {
        result = ENDIAN_LITTLE;
    } else if (nData == XELF_DEF::S_ELFDATA2MSB) {
        result = ENDIAN_BIG;
    }

    return result;
}

qint64 XELF::getEhdrOffset()
{
    return 0;
}

qint64 XELF::getEhdr32Size()
{
    return sizeof(XELF_DEF::Elf32_Ehdr);
}

qint64 XELF::getEhdr64Size()
{
    return sizeof(XELF_DEF::Elf64_Ehdr);
}

quint32 XELF::getIdent_Magic()
{
    return read_uint32(XELF_DEF::S_EI_MAG0);
}

void XELF::setIdent_Magic(quint32 nValue)
{
    write_uint32(XELF_DEF::S_EI_MAG0, nValue);
}

quint8 XELF::getIdent_mag(qint32 nMag)
{
    quint8 nValue = 0;

    if (nMag < 4) {
        nValue = read_uint8(nMag);
    }

    return nValue;
}

void XELF::setIdent_mag(quint8 nValue, qint32 nMag)
{
    if (nMag < 4) {
        write_uint8(nMag, nValue);
    }
}

quint32 XELF::getIdent_mag_LE()
{
    return read_uint32(0, false);
}

void XELF::setIdent_mag_LE(quint32 nValue)
{
    write_uint32(0, nValue, false);
}

quint8 XELF::getIdent_class()
{
    return read_uint8(XELF_DEF::S_EI_CLASS);
}

void XELF::setIdent_class(quint8 nValue)
{
    write_uint8(XELF_DEF::S_EI_CLASS, nValue);
}

quint8 XELF::getIdent_data()
{
    return read_uint8(XELF_DEF::S_EI_DATA);
}

void XELF::setIdent_data(quint8 nValue)
{
    write_uint8(XELF_DEF::S_EI_DATA, nValue);
}

quint8 XELF::getIdent_version()
{
    return read_uint8(XELF_DEF::S_EI_VERSION);
}

void XELF::setIdent_version(quint8 nValue)
{
    write_uint8(XELF_DEF::S_EI_VERSION, nValue);
}

quint8 XELF::getIdent_osabi()
{
    return read_uint8(XELF_DEF::S_EI_OSABI);
}

void XELF::setIdent_osabi(quint8 nValue)
{
    write_uint8(XELF_DEF::S_EI_OSABI, nValue);
}

quint8 XELF::getIdent_abiversion()
{
    return read_uint8(XELF_DEF::S_EI_ABIVERSION);
}

void XELF::setIdent_abiversion(quint8 nValue)
{
    write_uint8(XELF_DEF::S_EI_ABIVERSION, nValue);
}

quint8 XELF::getIdent_pad(qint32 nPad)
{
    quint8 nValue = 0;

    if (nPad < 7) {
        nValue = read_uint8(XELF_DEF::S_EI_ABIVERSION + 1 + nPad);
    }

    return nValue;
}

void XELF::setIdent_pad(quint8 nValue, qint32 nPad)
{
    if (nPad < 7) {
        write_uint8(XELF_DEF::S_EI_ABIVERSION + 1 + nPad, nValue);
    }
}

quint16 XELF::getHdr32_type()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_type), isBigEndian());
}

void XELF::setHdr32_type(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_type), nValue, isBigEndian());
}

quint16 XELF::getHdr32_machine()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_machine), isBigEndian());
}

void XELF::setHdr32_machine(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_machine), nValue, isBigEndian());
}

quint32 XELF::getHdr32_version()
{
    return read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_version), isBigEndian());
}

void XELF::setHdr32_version(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_version), nValue, isBigEndian());
}

quint32 XELF::getHdr32_entry()
{
    return read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_entry), isBigEndian());
}

void XELF::setHdr32_entry(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_entry), nValue, isBigEndian());
}

quint32 XELF::getHdr32_phoff()
{
    return read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_phoff), isBigEndian());
}

void XELF::setHdr32_phoff(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_phoff), nValue, isBigEndian());
}

quint32 XELF::getHdr32_shoff()
{
    return read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_shoff), isBigEndian());
}

void XELF::setHdr32_shoff(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_shoff), nValue, isBigEndian());
}

quint32 XELF::getHdr32_flags()
{
    return read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_flags), isBigEndian());
}

void XELF::setHdr32_flags(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_flags), nValue, isBigEndian());
}

quint16 XELF::getHdr32_ehsize()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_ehsize), isBigEndian());
}

void XELF::setHdr32_ehsize(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_ehsize), nValue, isBigEndian());
}

quint16 XELF::getHdr32_phentsize()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_phentsize), isBigEndian());
}

void XELF::setHdr32_phentsize(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_phentsize), nValue, isBigEndian());
}

quint16 XELF::getHdr32_phnum()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_phnum), isBigEndian());
}

void XELF::setHdr32_phnum(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_phnum), nValue, isBigEndian());
}

quint16 XELF::getHdr32_shentsize()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shentsize), isBigEndian());
}

void XELF::setHdr32_shentsize(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shentsize), nValue, isBigEndian());
}

quint16 XELF::getHdr32_shnum()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shnum), isBigEndian());
}

void XELF::setHdr32_shnum(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shnum), nValue, isBigEndian());
}

quint16 XELF::getHdr32_shstrndx()
{
    return read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shstrndx), isBigEndian());
}

void XELF::setHdr32_shstrndx(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shstrndx), nValue, isBigEndian());
}

quint16 XELF::getHdr64_type()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_type), isBigEndian());
}

void XELF::setHdr64_type(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_type), nValue, isBigEndian());
}

quint16 XELF::getHdr64_machine()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_machine), isBigEndian());
}

void XELF::setHdr64_machine(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_machine), nValue, isBigEndian());
}

quint32 XELF::getHdr64_version()
{
    return read_uint32(offsetof(XELF_DEF::Elf64_Ehdr, e_version), isBigEndian());
}

void XELF::setHdr64_version(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf64_Ehdr, e_version), nValue, isBigEndian());
}

quint64 XELF::getHdr64_entry()
{
    return read_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_entry), isBigEndian());
}

void XELF::setHdr64_entry(quint64 nValue)
{
    write_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_entry), nValue, isBigEndian());
}

quint64 XELF::getHdr64_phoff()
{
    return read_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_phoff), isBigEndian());
}

void XELF::setHdr64_phoff(quint64 nValue)
{
    write_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_phoff), nValue, isBigEndian());
}

quint64 XELF::getHdr64_shoff()
{
    return read_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_shoff), isBigEndian());
}

void XELF::setHdr64_shoff(quint64 nValue)
{
    write_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_shoff), nValue, isBigEndian());
}

quint32 XELF::getHdr64_flags()
{
    return read_uint32(offsetof(XELF_DEF::Elf64_Ehdr, e_flags), isBigEndian());
}

void XELF::setHdr64_flags(quint32 nValue)
{
    write_uint32(offsetof(XELF_DEF::Elf64_Ehdr, e_flags), nValue, isBigEndian());
}

quint16 XELF::getHdr64_ehsize()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_ehsize), isBigEndian());
}

void XELF::setHdr64_ehsize(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_ehsize), nValue, isBigEndian());
}

quint16 XELF::getHdr64_phentsize()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_phentsize), isBigEndian());
}

void XELF::setHdr64_phentsize(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_phentsize), nValue, isBigEndian());
}

quint16 XELF::getHdr64_phnum()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_phnum), isBigEndian());
}

void XELF::setHdr64_phnum(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_phnum), nValue, isBigEndian());
}

quint16 XELF::getHdr64_shentsize()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shentsize), isBigEndian());
}

void XELF::setHdr64_shentsize(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shentsize), nValue, isBigEndian());
}

quint16 XELF::getHdr64_shnum()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shnum), isBigEndian());
}

void XELF::setHdr64_shnum(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shnum), nValue, isBigEndian());
}

quint16 XELF::getHdr64_shstrndx()
{
    return read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shstrndx), isBigEndian());
}

void XELF::setHdr64_shstrndx(quint16 nValue)
{
    write_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shstrndx), nValue, isBigEndian());
}

XELF_DEF::Elf_Ehdr XELF::getHdr()
{
    XELF_DEF::Elf_Ehdr result = {};

    bool bIsbigEndian = isBigEndian();

    if (!is64()) {
        result.e_type = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_type), bIsbigEndian);
        result.e_machine = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_machine), bIsbigEndian);
        result.e_version = read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_version), bIsbigEndian);
        result.e_entry = read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_entry), bIsbigEndian);
        result.e_phoff = read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_phoff), bIsbigEndian);
        result.e_shoff = read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_shoff), bIsbigEndian);
        result.e_flags = read_uint32(offsetof(XELF_DEF::Elf32_Ehdr, e_flags), bIsbigEndian);
        result.e_ehsize = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_ehsize), bIsbigEndian);
        result.e_phentsize = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_phentsize), bIsbigEndian);
        result.e_phnum = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_phnum), bIsbigEndian);
        result.e_shentsize = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shentsize), bIsbigEndian);
        result.e_shnum = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shnum), bIsbigEndian);
        result.e_shstrndx = read_uint16(offsetof(XELF_DEF::Elf32_Ehdr, e_shstrndx), bIsbigEndian);
    } else {
        result.e_type = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_type), bIsbigEndian);
        result.e_machine = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_machine), bIsbigEndian);
        result.e_version = read_uint32(offsetof(XELF_DEF::Elf64_Ehdr, e_version), bIsbigEndian);
        result.e_entry = read_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_entry), bIsbigEndian);
        result.e_phoff = read_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_phoff), bIsbigEndian);
        result.e_shoff = read_uint64(offsetof(XELF_DEF::Elf64_Ehdr, e_shoff), bIsbigEndian);
        result.e_flags = read_uint32(offsetof(XELF_DEF::Elf64_Ehdr, e_flags), bIsbigEndian);
        result.e_ehsize = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_ehsize), bIsbigEndian);
        result.e_phentsize = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_phentsize), bIsbigEndian);
        result.e_phnum = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_phnum), bIsbigEndian);
        result.e_shentsize = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shentsize), bIsbigEndian);
        result.e_shnum = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shnum), bIsbigEndian);
        result.e_shstrndx = read_uint16(offsetof(XELF_DEF::Elf64_Ehdr, e_shstrndx), bIsbigEndian);
    }

    return result;
}

const QString XELF::PREFIX_ET = "ET";
const QString XELF::PREFIX_EM = "EM";
const QString XELF::PREFIX_EV = "EV";
const QString XELF::PREFIX_ELFCLASS = "ELFCLASS";
const QString XELF::PREFIX_ELFDATA = "ELFDATA";
const QString XELF::PREFIX_ELFOSABI = "ELFOSABI";
const QString XELF::PREFIX_SHT = "SHT";
const QString XELF::PREFIX_SHF = "SHF";
const QString XELF::PREFIX_PT = "PT";
const QString XELF::PREFIX_PF = "PF";
const QString XELF::PREFIX_DT = "DT";
const QString XELF::PREFIX_R = "R";
const QString XELF::PREFIX_STB = "STB";
const QString XELF::PREFIX_STT = "STT";

QMap<quint64, QString> XELF::getTypes()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_Types, sizeof(_TABLE_XELF_Types) / sizeof(XBinary::XIDSTRING), PREFIX_ET);
}

QMap<quint64, QString> XELF::getTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_Types, sizeof(_TABLE_XELF_Types) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getMachines()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_Machines, sizeof(_TABLE_XELF_Machines) / sizeof(XBinary::XIDSTRING), PREFIX_EM);
}

QMap<quint64, QString> XELF::getMachinesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_Machines, sizeof(_TABLE_XELF_Machines) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getHeaderVersionList()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_Versions, sizeof(_TABLE_XELF_Versions) / sizeof(XBinary::XIDSTRING), PREFIX_EV);
}

QMap<quint64, QString> XELF::getIndentMag()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_IndentMag, sizeof(_TABLE_XELF_IndentMag) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getIndentMagS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_IndentMag, sizeof(_TABLE_XELF_IndentMag) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getIndentClasses()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_IndentClasses, sizeof(_TABLE_XELF_IndentClasses) / sizeof(XBinary::XIDSTRING), PREFIX_ELFCLASS);
}

QMap<quint64, QString> XELF::getIndentClassesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_IndentClasses, sizeof(_TABLE_XELF_IndentClasses) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getIndentDatas()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_IndentDatas, sizeof(_TABLE_XELF_IndentDatas) / sizeof(XBinary::XIDSTRING), PREFIX_ELFDATA);
}

QMap<quint64, QString> XELF::getIndentDatasS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_IndentDatas, sizeof(_TABLE_XELF_IndentDatas) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getIndentVersions()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_Versions, sizeof(_TABLE_XELF_Versions) / sizeof(XBinary::XIDSTRING), PREFIX_EV);
}

QMap<quint64, QString> XELF::getIndentVersionsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_Versions, sizeof(_TABLE_XELF_Versions) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getIndentOsabis()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_IndentOsabis, sizeof(_TABLE_XELF_IndentOsabis) / sizeof(XBinary::XIDSTRING), PREFIX_ELFOSABI);
}

QMap<quint64, QString> XELF::getIndentOsabisS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_IndentOsabis, sizeof(_TABLE_XELF_IndentOsabis) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getSectionTypes(const QString &sArch)
{
    QMap<quint64, QString> mapResult =
        XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_SectionTypes, sizeof(_TABLE_XELF_SectionTypes) / sizeof(XBinary::XIDSTRING), PREFIX_SHT);

    XBinary::XIDSTRING *pArchTable = nullptr;
    qint32 nArchCount = 0;

    if (sArch == "ARM") {
        pArchTable = _TABLE_XELF_SectionTypes_ARM;
        nArchCount = sizeof(_TABLE_XELF_SectionTypes_ARM) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "MIPS") {
        pArchTable = _TABLE_XELF_SectionTypes_MIPS;
        nArchCount = sizeof(_TABLE_XELF_SectionTypes_MIPS) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "AMD64") {
        pArchTable = _TABLE_XELF_SectionTypes_AMD64;
        nArchCount = sizeof(_TABLE_XELF_SectionTypes_AMD64) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nArchCount; i++) {
        mapResult.insert(pArchTable[i].nID, PREFIX_SHT + "_" + pArchTable[i].sString);
    }

    return mapResult;
}

QMap<quint64, QString> XELF::getSectionTypesS(const QString &sArch)
{
    QMap<quint64, QString> mapResult = XBinary::XIDSTRING_createMap(_TABLE_XELF_SectionTypes, sizeof(_TABLE_XELF_SectionTypes) / sizeof(XBinary::XIDSTRING));

    XBinary::XIDSTRING *pArchTable = nullptr;
    qint32 nArchCount = 0;

    if (sArch == "ARM") {
        pArchTable = _TABLE_XELF_SectionTypes_ARM;
        nArchCount = sizeof(_TABLE_XELF_SectionTypes_ARM) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "MIPS") {
        pArchTable = _TABLE_XELF_SectionTypes_MIPS;
        nArchCount = sizeof(_TABLE_XELF_SectionTypes_MIPS) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "AMD64") {
        pArchTable = _TABLE_XELF_SectionTypes_AMD64;
        nArchCount = sizeof(_TABLE_XELF_SectionTypes_AMD64) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nArchCount; i++) {
        mapResult.insert(pArchTable[i].nID, pArchTable[i].sString);
    }

    return mapResult;
}

QMap<quint64, QString> XELF::getSectionFlags()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_SectionFlags, sizeof(_TABLE_XELF_SectionFlags) / sizeof(XBinary::XIDSTRING), PREFIX_SHF);
}

QMap<quint64, QString> XELF::getSectionFlagsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_SectionFlags, sizeof(_TABLE_XELF_SectionFlags) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getProgramTypes(qint32 nIndent, const QString &sArch)
{
    QMap<quint64, QString> mapResult =
        XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_ProgramTypes_Base, sizeof(_TABLE_XELF_ProgramTypes_Base) / sizeof(XBinary::XIDSTRING), PREFIX_PT);

    XBinary::XIDSTRING *pOsabiTable = _TABLE_XELF_ProgramTypes_GNU;
    qint32 nOsabiCount = sizeof(_TABLE_XELF_ProgramTypes_GNU) / sizeof(XBinary::XIDSTRING);

    if (nIndent == XELF_DEF::S_ELFOSABI_SOLARIS) {
        pOsabiTable = _TABLE_XELF_ProgramTypes_Solaris;
        nOsabiCount = sizeof(_TABLE_XELF_ProgramTypes_Solaris) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nOsabiCount; i++) {
        mapResult.insert(pOsabiTable[i].nID, PREFIX_PT + "_" + pOsabiTable[i].sString);
    }

    if (nIndent == XELF_DEF::S_ELFOSABI_OPENBSD) {
        qint32 nCount = sizeof(_TABLE_XELF_ProgramTypes_OpenBSD) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_ProgramTypes_OpenBSD[i].nID, PREFIX_PT + "_" + _TABLE_XELF_ProgramTypes_OpenBSD[i].sString);
        }
    }

    {
        qint32 nCount = sizeof(_TABLE_XELF_ProgramTypes_Cont) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_ProgramTypes_Cont[i].nID, PREFIX_PT + "_" + _TABLE_XELF_ProgramTypes_Cont[i].sString);
        }
    }

    XBinary::XIDSTRING *pArchTable = _TABLE_XELF_ProgramTypes_LOPROC;
    qint32 nArchCount = sizeof(_TABLE_XELF_ProgramTypes_LOPROC) / sizeof(XBinary::XIDSTRING);

    if (sArch == "ARM") {
        pArchTable = _TABLE_XELF_ProgramTypes_ARM;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_ARM) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "MIPS") {
        pArchTable = _TABLE_XELF_ProgramTypes_MIPS;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_MIPS) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "AARCH64") {
        pArchTable = _TABLE_XELF_ProgramTypes_AARCH64;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_AARCH64) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "S390") {
        pArchTable = _TABLE_XELF_ProgramTypes_S390;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_S390) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nArchCount; i++) {
        mapResult.insert(pArchTable[i].nID, PREFIX_PT + "_" + pArchTable[i].sString);
    }

    {
        qint32 nCount = sizeof(_TABLE_XELF_ProgramTypes_Tail) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_ProgramTypes_Tail[i].nID, PREFIX_PT + "_" + _TABLE_XELF_ProgramTypes_Tail[i].sString);
        }
    }

    return mapResult;
}

QMap<quint64, QString> XELF::getProgramTypesS(qint32 nIndent, const QString &sArch)
{
    QMap<quint64, QString> mapResult = XBinary::XIDSTRING_createMap(_TABLE_XELF_ProgramTypes_Base, sizeof(_TABLE_XELF_ProgramTypes_Base) / sizeof(XBinary::XIDSTRING));

    XBinary::XIDSTRING *pOsabiTable = _TABLE_XELF_ProgramTypes_GNU;
    qint32 nOsabiCount = sizeof(_TABLE_XELF_ProgramTypes_GNU) / sizeof(XBinary::XIDSTRING);

    if (nIndent == XELF_DEF::S_ELFOSABI_SOLARIS) {
        pOsabiTable = _TABLE_XELF_ProgramTypes_Solaris;
        nOsabiCount = sizeof(_TABLE_XELF_ProgramTypes_Solaris) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nOsabiCount; i++) {
        mapResult.insert(pOsabiTable[i].nID, pOsabiTable[i].sString);
    }

    if (nIndent == XELF_DEF::S_ELFOSABI_OPENBSD) {
        qint32 nCount = sizeof(_TABLE_XELF_ProgramTypes_OpenBSD) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_ProgramTypes_OpenBSD[i].nID, _TABLE_XELF_ProgramTypes_OpenBSD[i].sString);
        }
    }

    {
        qint32 nCount = sizeof(_TABLE_XELF_ProgramTypes_Cont) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_ProgramTypes_Cont[i].nID, _TABLE_XELF_ProgramTypes_Cont[i].sString);
        }
    }

    XBinary::XIDSTRING *pArchTable = _TABLE_XELF_ProgramTypes_LOPROC;
    qint32 nArchCount = sizeof(_TABLE_XELF_ProgramTypes_LOPROC) / sizeof(XBinary::XIDSTRING);

    if (sArch == "ARM") {
        pArchTable = _TABLE_XELF_ProgramTypes_ARM;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_ARM) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "MIPS") {
        pArchTable = _TABLE_XELF_ProgramTypes_MIPS;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_MIPS) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "AARCH64") {
        pArchTable = _TABLE_XELF_ProgramTypes_AARCH64;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_AARCH64) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "S390") {
        pArchTable = _TABLE_XELF_ProgramTypes_S390;
        nArchCount = sizeof(_TABLE_XELF_ProgramTypes_S390) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nArchCount; i++) {
        mapResult.insert(pArchTable[i].nID, pArchTable[i].sString);
    }

    {
        qint32 nCount = sizeof(_TABLE_XELF_ProgramTypes_Tail) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_ProgramTypes_Tail[i].nID, _TABLE_XELF_ProgramTypes_Tail[i].sString);
        }
    }

    return mapResult;
}

QMap<quint64, QString> XELF::getProgramFlags()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_ProgramFlags, sizeof(_TABLE_XELF_ProgramFlags) / sizeof(XBinary::XIDSTRING), PREFIX_PF);
}

QMap<quint64, QString> XELF::getProgramFlagsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_ProgramFlags, sizeof(_TABLE_XELF_ProgramFlags) / sizeof(XBinary::XIDSTRING));
}

quint32 XELF::getSectionStringTable()
{
    return getSectionStringTable(is64());
}

quint32 XELF::getSectionStringTable(bool bIs64)
{
    quint32 nResult = 0;

    if (bIs64) {
        nResult = getHdr64_shstrndx();
    } else {
        nResult = getHdr32_shstrndx();
    }

    // SHN_XINDEX: the real index is in sh_link of section header 0 (more than 0xFF00 sections)
    if ((nResult == 0) || (nResult == XELF_DEF::S_SHN_XINDEX)) {
        quint64 nOffset = 0;

        if (bIs64) {
            nOffset = getHdr64_shoff();
        } else {
            nOffset = getHdr32_shoff();
        }

        if (nOffset) {
            bool bIsBigEndian = isBigEndian();

            if (bIs64) {
                XELF_DEF::Elf64_Shdr record = _readElf64_Shdr(nOffset, bIsBigEndian);
                nResult = record.sh_link;
            } else {
                XELF_DEF::Elf32_Shdr record = _readElf32_Shdr(nOffset, bIsBigEndian);
                nResult = record.sh_link;
            }
        }
    }

    return nResult;
}

XBinary::OFFSETSIZE XELF::getSectionOffsetSize(quint32 nSection)
{
    OFFSETSIZE osResult = {};

    if (is64()) {
        XELF_DEF::Elf64_Shdr section_header = getElf64_Shdr(nSection);
        osResult.nOffset = section_header.sh_offset;
        osResult.nSize = section_header.sh_size;
    } else {
        XELF_DEF::Elf32_Shdr section_header = getElf32_Shdr(nSection);
        osResult.nOffset = section_header.sh_offset;
        osResult.nSize = section_header.sh_size;
    }

    return osResult;
}

QMap<quint32, QString> XELF::getStringsFromSection(quint32 nSection)
{
    QMap<quint32, QString> mapResult;

    if (nSection != XELF_DEF::S_SHN_UNDEF) {
        QByteArray baSection = getSection(nSection);

        mapResult = getStringsFromSectionData(&baSection);
    }

    return mapResult;
}

QMap<quint32, QString> XELF::getStringsFromSectionData(QByteArray *pbaData)
{
    QMap<quint32, QString> mapResult;

    qint32 nSize = pbaData->size();
    char *pOffset = pbaData->data();
    quint32 nCurrentOffset = 0;

    while (nSize > 0) {
        QString sString(pOffset + nCurrentOffset);

        if (sString.length()) {
            mapResult.insert(nCurrentOffset, sString);
        }

        nCurrentOffset += (quint32)sString.length() + 1;
        nSize -= sString.length() + 1;
    }

    return mapResult;
}

QString XELF::getStringFromSection(quint32 nIndex, quint32 nSection)
{
    QString sResult;

    XBinary::OFFSETSIZE osRegion = getSectionOffsetSize(nSection);

    sResult = getStringFromIndex(osRegion.nOffset, osRegion.nSize, nIndex);

    return sResult;
}

QMap<quint32, QString> XELF::getStringsFromMainSection()
{
    quint32 nSection = getSectionStringTable();

    return getStringsFromSection(nSection);
}

QString XELF::getStringFromMainSection(quint32 nIndex)
{
    quint32 nSection = getSectionStringTable();

    return getStringFromSection(nIndex, nSection);  // TODO optimize
}

QByteArray XELF::getSection(quint32 nIndex)
{
    qint64 nOffset = 0;
    qint64 nSize = 0;

    if (is64()) {
        XELF_DEF::Elf64_Shdr section_header = getElf64_Shdr(nIndex);
        nSize = section_header.sh_size;
        nOffset = (isImage()) ? (section_header.sh_addr) : (section_header.sh_offset);
    } else {
        XELF_DEF::Elf32_Shdr section_header = getElf32_Shdr(nIndex);
        nSize = section_header.sh_size;
        nOffset = (isImage()) ? (section_header.sh_addr) : (section_header.sh_offset);
    }

    return read_array(nOffset, nSize);
}

bool XELF::isSectionValid(quint32 nIndex)
{
    quint32 nNumberOfSections = getNumberOfSections();

    return (nIndex < nNumberOfSections) && (nIndex != (quint32)-1);
}

QList<XELF_DEF::Elf32_Shdr> XELF::getElf32_ShdrList(qint32 nLimit)
{
    QList<XELF_DEF::Elf32_Shdr> listResult;

    quint32 nNumberOfSections = getNumberOfSections();
    quint32 nOffset = getHdr32_shoff();

    if (nOffset) {
        bool bIsBigEndian = isBigEndian();

        if (nLimit != -1) {
            nNumberOfSections = qMin((quint32)nLimit, nNumberOfSections);
        }

        // Hostile e_shnum / sh_size(0): never read more headers than the device holds
        quint64 nMaxNumberOfSections = (quint64)_xelfClampSize((qint64)nOffset, (qint64)nNumberOfSections * (qint64)sizeof(XELF_DEF::Elf32_Shdr), getSize()) / sizeof(XELF_DEF::Elf32_Shdr);
        nNumberOfSections = (quint32)qMin((quint64)nNumberOfSections, nMaxNumberOfSections);

        QByteArray baTable;

        if (nNumberOfSections > 1) {
            baTable = read_array((qint64)nOffset, (qint64)nNumberOfSections * (qint64)sizeof(XELF_DEF::Elf32_Shdr));
        }

        if (baTable.size() == (qint64)nNumberOfSections * (qint64)sizeof(XELF_DEF::Elf32_Shdr)) {
            const uchar *pData = (const uchar *)baTable.constData();

            for (quint32 i = 0; i < nNumberOfSections; i++) {
                listResult.append(_xelfDecodeElf32_Shdr(pData + (qint64)i * (qint64)sizeof(XELF_DEF::Elf32_Shdr), bIsBigEndian));
            }
        } else {
            for (quint32 i = 0; i < nNumberOfSections; i++) {
                XELF_DEF::Elf32_Shdr record = _readElf32_Shdr(nOffset, bIsBigEndian);

                listResult.append(record);

                nOffset += sizeof(XELF_DEF::Elf32_Shdr);
            }
        }
    }

    return listResult;
}

bool XELF::handleInternalInfo(PDSTRUCT *pPdStruct)
{
    bool bResult = true;

    if (!isInternalInfoHandled()) {
        bResult = XBinary::handleInternalInfo(pPdStruct);
        if (!bResult) return false;

        XBinary::INTERNAL_INFO *pInfo = static_cast<XBinary::INTERNAL_INFO *>(XBinary::getInternalInfo(pPdStruct));
        if (!pInfo) return false;

        static_cast<XBinary::INTERNAL_INFO &>(m_internalInfo) = *pInfo;
        setIsInternalInfoHandled(true);
    }

    return bResult;
}

void *XELF::getInternalInfo(PDSTRUCT *pPdStruct)
{
    const bool bHandled = handleInternalInfo(pPdStruct);
    if (!bHandled) return nullptr;

    return &m_internalInfo;
}

void XELF::setInternalInfo(void *pInternalInfo)
{
    if (pInternalInfo) {
        m_internalInfo = *static_cast<INTERNAL_INFO *>(pInternalInfo);
        XBinary::setInternalInfo(static_cast<XBinary::INTERNAL_INFO *>(&m_internalInfo));
        setIsInternalInfoHandled(true);
    } else {
        m_internalInfo = INTERNAL_INFO();
        XBinary::setInternalInfo(nullptr);
        setIsInternalInfoHandled(false);
    }
}

QList<XELF_DEF::Elf64_Shdr> XELF::getElf64_ShdrList(qint32 nLimit)
{
    QList<XELF_DEF::Elf64_Shdr> listResult;

    quint32 nNumberOfSections = getNumberOfSections();

    quint64 nOffset = getHdr64_shoff();

    if (nOffset) {
        bool bIsBigEndian = isBigEndian();

        if (nLimit != -1) {
            nNumberOfSections = qMin((quint32)nLimit, nNumberOfSections);
        }

        // Hostile e_shnum / sh_size(0): never read more headers than the device holds
        quint64 nMaxNumberOfSections = (quint64)_xelfClampSize((qint64)nOffset, (qint64)nNumberOfSections * (qint64)sizeof(XELF_DEF::Elf64_Shdr), getSize()) / sizeof(XELF_DEF::Elf64_Shdr);
        nNumberOfSections = (quint32)qMin((quint64)nNumberOfSections, nMaxNumberOfSections);

        QByteArray baTable;

        if (nNumberOfSections > 1) {
            baTable = read_array((qint64)nOffset, (qint64)nNumberOfSections * (qint64)sizeof(XELF_DEF::Elf64_Shdr));
        }

        if (baTable.size() == (qint64)nNumberOfSections * (qint64)sizeof(XELF_DEF::Elf64_Shdr)) {
            const uchar *pData = (const uchar *)baTable.constData();

            for (quint32 i = 0; i < nNumberOfSections; i++) {
                listResult.append(_xelfDecodeElf64_Shdr(pData + (qint64)i * (qint64)sizeof(XELF_DEF::Elf64_Shdr), bIsBigEndian));
            }
        } else {
            for (quint32 i = 0; i < nNumberOfSections; i++) {
                XELF_DEF::Elf64_Shdr record = _readElf64_Shdr(nOffset, bIsBigEndian);

                listResult.append(record);

                nOffset += sizeof(XELF_DEF::Elf64_Shdr);
            }
        }
    }

    return listResult;
}

QList<XELF_DEF::Elf_Shdr> XELF::getElf_ShdrList(qint32 nLimit)
{
    QList<XELF_DEF::Elf_Shdr> listResult;

    bool bIs64 = is64();

    if (bIs64) {
        QList<XELF_DEF::Elf64_Shdr> listSectionHeaders = getElf64_ShdrList(nLimit);
        qint32 nNumberOfSections = listSectionHeaders.count();

        for (qint32 i = 0; i < nNumberOfSections; i++) {
            XELF_DEF::Elf_Shdr record = {};

            record.sh_name = listSectionHeaders.at(i).sh_name;
            record.sh_type = listSectionHeaders.at(i).sh_type;
            record.sh_flags = listSectionHeaders.at(i).sh_flags;
            record.sh_addr = listSectionHeaders.at(i).sh_addr;
            record.sh_offset = listSectionHeaders.at(i).sh_offset;
            record.sh_size = listSectionHeaders.at(i).sh_size;
            record.sh_link = listSectionHeaders.at(i).sh_link;
            record.sh_info = listSectionHeaders.at(i).sh_info;
            record.sh_addralign = listSectionHeaders.at(i).sh_addralign;
            record.sh_entsize = listSectionHeaders.at(i).sh_entsize;

            listResult.append(record);
        }
    } else {
        QList<XELF_DEF::Elf32_Shdr> listSectionHeaders = getElf32_ShdrList(nLimit);
        qint32 nNumberOfSections = listSectionHeaders.count();

        for (qint32 i = 0; i < nNumberOfSections; i++) {
            XELF_DEF::Elf_Shdr record = {};

            record.sh_name = listSectionHeaders.at(i).sh_name;
            record.sh_type = listSectionHeaders.at(i).sh_type;
            record.sh_flags = listSectionHeaders.at(i).sh_flags;
            record.sh_addr = listSectionHeaders.at(i).sh_addr;
            record.sh_offset = listSectionHeaders.at(i).sh_offset;
            record.sh_size = listSectionHeaders.at(i).sh_size;
            record.sh_link = listSectionHeaders.at(i).sh_link;
            record.sh_info = listSectionHeaders.at(i).sh_info;
            record.sh_addralign = listSectionHeaders.at(i).sh_addralign;
            record.sh_entsize = listSectionHeaders.at(i).sh_entsize;

            listResult.append(record);
        }
    }

    return listResult;
}

XELF_DEF::Elf32_Shdr XELF::getElf32_Shdr(quint32 nIndex)
{
    XELF_DEF::Elf32_Shdr result = {};

    quint32 nNumberOfSections = getNumberOfSections();
    quint32 nOffset = getHdr32_shoff();
    bool bIsBigEndian = isBigEndian();

    if (nIndex < nNumberOfSections) {
        nOffset += nIndex * sizeof(XELF_DEF::Elf32_Shdr);

        result = _readElf32_Shdr(nOffset, bIsBigEndian);
    }

    return result;
}

XELF_DEF::Elf64_Shdr XELF::getElf64_Shdr(quint32 nIndex)
{
    XELF_DEF::Elf64_Shdr result = {};

    quint32 nNumberOfSections = getNumberOfSections();
    quint64 nOffset = getHdr64_shoff();
    bool bIsBigEndian = isBigEndian();

    if (nIndex < nNumberOfSections) {
        nOffset += nIndex * sizeof(XELF_DEF::Elf64_Shdr);

        result = _readElf64_Shdr(nOffset, bIsBigEndian);
    }

    return result;
}

XELF_DEF::Elf32_Shdr XELF::_readElf32_Shdr(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf32_Shdr result = {};

    result.sh_name = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_name), bIsBigEndian);
    result.sh_type = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_type), bIsBigEndian);
    result.sh_flags = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_flags), bIsBigEndian);
    result.sh_addr = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_addr), bIsBigEndian);
    result.sh_offset = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_offset), bIsBigEndian);
    result.sh_size = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_size), bIsBigEndian);
    result.sh_link = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_link), bIsBigEndian);
    result.sh_info = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_info), bIsBigEndian);
    result.sh_addralign = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_addralign), bIsBigEndian);
    result.sh_entsize = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_entsize), bIsBigEndian);

    return result;
}

XELF_DEF::Elf64_Shdr XELF::_readElf64_Shdr(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf64_Shdr result = {};

    result.sh_name = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_name), bIsBigEndian);
    result.sh_type = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_type), bIsBigEndian);
    result.sh_flags = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_flags), bIsBigEndian);
    result.sh_addr = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_addr), bIsBigEndian);
    result.sh_offset = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_offset), bIsBigEndian);
    result.sh_size = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_size), bIsBigEndian);
    result.sh_link = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_link), bIsBigEndian);
    result.sh_info = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_info), bIsBigEndian);
    result.sh_addralign = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_addralign), bIsBigEndian);
    result.sh_entsize = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_entsize), bIsBigEndian);

    return result;
}

void XELF::_setElf32_Shdr_name(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_name), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_type(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_type), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_flags), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_addr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_addr), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_offset), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_size), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_link(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_link), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_info(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_info), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_addralign(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_addralign), nValue, isBigEndian());
}

void XELF::_setElf32_Shdr_entsize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Shdr, sh_entsize), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_name(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_name), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_type(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_type), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_flags(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_flags), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_addr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_addr), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_offset(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_offset), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_size(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_size), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_link(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_link), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_info(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_info), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_addralign(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_addralign), nValue, isBigEndian());
}

void XELF::_setElf64_Shdr_entsize(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Shdr, sh_entsize), nValue, isBigEndian());
}

quint32 XELF::getElf_Shdr_name(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_name;
    }

    return nResult;
}

quint32 XELF::getElf_Shdr_type(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_type;
    }

    return nResult;
}

quint64 XELF::getElf_Shdr_flags(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_flags;
    }

    return nResult;
}

quint64 XELF::getElf_Shdr_addr(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_addr;
    }

    return nResult;
}

quint64 XELF::getElf_Shdr_offset(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_offset;
    }

    return nResult;
}

quint64 XELF::getElf_Shdr_size(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_size;
    }

    return nResult;
}

quint32 XELF::getElf_Shdr_link(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_link;
    }

    return nResult;
}

quint32 XELF::getElf_Shdr_info(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_info;
    }

    return nResult;
}

quint64 XELF::getElf_Shdr_addralign(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_addralign;
    }

    return nResult;
}

quint64 XELF::getElf_Shdr_entsize(quint32 nIndex, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionHeaders->count()) {
        nResult = pListSectionHeaders->at(nIndex).sh_entsize;
    }

    return nResult;
}

qint64 XELF::getShdrOffset(quint32 nIndex)
{
    quint64 nResult = (quint64)-1;

    bool bIs64 = is64();
    quint32 nNumberOfSections = 0;

    if (bIs64) {
        nNumberOfSections = getNumberOfSections();

        if (nIndex < nNumberOfSections) {
            nResult = getHdr64_shoff() + nIndex * sizeof(XELF_DEF::Elf64_Shdr);
        }
    } else {
        nNumberOfSections = getNumberOfSections();

        if (nIndex < nNumberOfSections) {
            nResult = getHdr32_shoff() + nIndex * sizeof(XELF_DEF::Elf32_Shdr);
        }
    }

    return nResult;
}

qint64 XELF::getShdrSize()
{
    quint64 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = sizeof(XELF_DEF::Elf64_Shdr);
    } else {
        nResult = sizeof(XELF_DEF::Elf32_Shdr);
    }

    return nResult;
}

QList<XELF_DEF::Elf32_Phdr> XELF::getElf32_PhdrList(qint32 nLimit)
{
    QList<XELF_DEF::Elf32_Phdr> result;

    quint32 nNumberOfProgramms = getHdr32_phnum();

    if (nLimit != -1) {
        nNumberOfProgramms = qMin((quint32)nLimit, nNumberOfProgramms);
    }

    quint32 nOffset = getHdr32_phoff();
    bool bIsBigEndian = isBigEndian();

    {
        quint64 nMaxNumberOfProgramms = (quint64)_xelfClampSize((qint64)nOffset, (qint64)nNumberOfProgramms * (qint64)sizeof(XELF_DEF::Elf32_Phdr), getSize()) / sizeof(XELF_DEF::Elf32_Phdr);
        nNumberOfProgramms = (quint32)qMin((quint64)nNumberOfProgramms, nMaxNumberOfProgramms);
    }

    for (quint32 i = 0; i < nNumberOfProgramms; i++) {
        XELF_DEF::Elf32_Phdr record = _readElf32_Phdr(nOffset, bIsBigEndian);

        result.append(record);

        nOffset += sizeof(XELF_DEF::Elf32_Phdr);
    }

    return result;
}

QList<XELF_DEF::Elf64_Phdr> XELF::getElf64_PhdrList(qint32 nLimit)
{
    QList<XELF_DEF::Elf64_Phdr> result;

    quint32 nNumberOfProgramms = getHdr64_phnum();

    if (nLimit != -1) {
        nNumberOfProgramms = qMin((quint32)nLimit, nNumberOfProgramms);
    }

    quint64 nOffset = getHdr64_phoff();
    bool bIsBigEndian = isBigEndian();

    {
        quint64 nMaxNumberOfProgramms = (quint64)_xelfClampSize((qint64)nOffset, (qint64)nNumberOfProgramms * (qint64)sizeof(XELF_DEF::Elf64_Phdr), getSize()) / sizeof(XELF_DEF::Elf64_Phdr);
        nNumberOfProgramms = (quint32)qMin((quint64)nNumberOfProgramms, nMaxNumberOfProgramms);
    }

    for (quint32 i = 0; i < nNumberOfProgramms; i++) {
        XELF_DEF::Elf64_Phdr record = _readElf64_Phdr(nOffset, bIsBigEndian);

        result.append(record);

        nOffset += sizeof(XELF_DEF::Elf64_Phdr);
    }

    return result;
}

QList<XELF_DEF::Elf_Phdr> XELF::getElf_PhdrList(qint32 nLimit)
{
    QList<XELF_DEF::Elf_Phdr> listResult;

    bool bIs64 = is64();

    if (bIs64) {
        QList<XELF_DEF::Elf64_Phdr> listProgramHeaders = getElf64_PhdrList(nLimit);

        qint32 nNumberOfPrograms = listProgramHeaders.count();

        for (qint32 i = 0; i < nNumberOfPrograms; i++) {
            XELF_DEF::Elf_Phdr record = {};

            record.p_type = listProgramHeaders.at(i).p_type;
            record.p_flags = listProgramHeaders.at(i).p_flags;
            record.p_offset = listProgramHeaders.at(i).p_offset;
            record.p_vaddr = listProgramHeaders.at(i).p_vaddr;
            record.p_paddr = listProgramHeaders.at(i).p_paddr;
            record.p_filesz = listProgramHeaders.at(i).p_filesz;
            record.p_memsz = listProgramHeaders.at(i).p_memsz;
            record.p_align = listProgramHeaders.at(i).p_align;

            listResult.append(record);
        }
    } else {
        QList<XELF_DEF::Elf32_Phdr> listProgramHeaders = getElf32_PhdrList(nLimit);

        qint32 nNumberOfPrograms = listProgramHeaders.count();

        for (qint32 i = 0; i < nNumberOfPrograms; i++) {
            XELF_DEF::Elf_Phdr record = {};

            record.p_type = listProgramHeaders.at(i).p_type;
            record.p_flags = listProgramHeaders.at(i).p_flags;
            record.p_offset = listProgramHeaders.at(i).p_offset;
            record.p_vaddr = listProgramHeaders.at(i).p_vaddr;
            record.p_paddr = listProgramHeaders.at(i).p_paddr;
            record.p_filesz = listProgramHeaders.at(i).p_filesz;
            record.p_memsz = listProgramHeaders.at(i).p_memsz;
            record.p_align = listProgramHeaders.at(i).p_align;

            listResult.append(record);
        }
    }

    return listResult;
}

XELF_DEF::Elf32_Phdr XELF::getElf32_Phdr(quint32 nIndex)
{
    XELF_DEF::Elf32_Phdr result = {};

    quint32 nNumberOfPrograms = getHdr32_phnum();
    quint32 nOffset = getHdr32_phoff();
    bool bIsBigEndian = isBigEndian();

    if (nIndex < nNumberOfPrograms) {
        nOffset += nIndex * sizeof(XELF_DEF::Elf32_Phdr);
        result = _readElf32_Phdr(nOffset, bIsBigEndian);
    }

    return result;
}

XELF_DEF::Elf64_Phdr XELF::getElf64_Phdr(quint32 nIndex)
{
    XELF_DEF::Elf64_Phdr result = {};

    quint32 nNumberOfPrograms = getHdr64_phnum();
    quint64 nOffset = getHdr64_phoff();
    bool bIsBigEndian = isBigEndian();

    if (nIndex < nNumberOfPrograms) {
        nOffset += nIndex * sizeof(XELF_DEF::Elf64_Phdr);
        result = _readElf64_Phdr(nOffset, bIsBigEndian);
    }

    return result;
}

XELF_DEF::Elf32_Phdr XELF::_readElf32_Phdr(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf32_Phdr result = {};

    result.p_type = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_type), bIsBigEndian);
    result.p_offset = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_offset), bIsBigEndian);
    result.p_vaddr = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_vaddr), bIsBigEndian);
    result.p_paddr = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_paddr), bIsBigEndian);
    result.p_filesz = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_filesz), bIsBigEndian);
    result.p_memsz = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_memsz), bIsBigEndian);
    result.p_flags = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_flags), bIsBigEndian);
    result.p_align = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_align), bIsBigEndian);

    return result;
}

XELF_DEF::Elf64_Phdr XELF::_readElf64_Phdr(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf64_Phdr result = {};

    result.p_type = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_type), bIsBigEndian);
    result.p_offset = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_offset), bIsBigEndian);
    result.p_vaddr = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_vaddr), bIsBigEndian);
    result.p_paddr = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_paddr), bIsBigEndian);
    result.p_filesz = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_filesz), bIsBigEndian);
    result.p_memsz = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_memsz), bIsBigEndian);
    result.p_flags = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_flags), bIsBigEndian);
    result.p_align = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_align), bIsBigEndian);

    return result;
}

void XELF::_setElf32_Phdr_type(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_type), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_offset), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_vaddr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_vaddr), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_paddr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_paddr), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_filesz(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_filesz), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_memsz(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_memsz), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_flags), nValue, isBigEndian());
}

void XELF::_setElf32_Phdr_align(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Phdr, p_align), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_type(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_type), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_offset(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_offset), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_vaddr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_vaddr), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_paddr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_paddr), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_filesz(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_filesz), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_memsz(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_memsz), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_flags), nValue, isBigEndian());
}

void XELF::_setElf64_Phdr_align(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Phdr, p_align), nValue, isBigEndian());
}

quint32 XELF::getElf_Phdr_type(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_type;
    }

    return nResult;
}

quint64 XELF::getElf_Phdr_offset(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_offset;
    }

    return nResult;
}

quint64 XELF::getElf_Phdr_vaddr(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_vaddr;
    }

    return nResult;
}

quint64 XELF::getElf_Phdr_paddr(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_paddr;
    }

    return nResult;
}

quint64 XELF::getElf_Phdr_filesz(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_filesz;
    }

    return nResult;
}

quint64 XELF::getElf_Phdr_memsz(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_memsz;
    }

    return nResult;
}

quint32 XELF::getElf_Phdr_flags(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_flags;
    }

    return nResult;
}

quint64 XELF::getElf_Phdr_align(quint32 nIndex, QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    quint64 nResult = 0;

    if (nIndex < (quint32)pListProgramHeaders->count()) {
        nResult = pListProgramHeaders->at(nIndex).p_align;
    }

    return nResult;
}

qint64 XELF::getPhdrOffset(quint32 nIndex)
{
    quint64 nResult = (quint64)-1;

    bool bIs64 = is64();
    quint32 nNumberOfPrograms = 0;

    if (bIs64) {
        nNumberOfPrograms = getHdr64_phnum();

        if (nIndex < nNumberOfPrograms) {
            nResult = getHdr64_phoff() + nIndex * sizeof(XELF_DEF::Elf64_Phdr);
        }
    } else {
        nNumberOfPrograms = getHdr32_phnum();

        if (nIndex < nNumberOfPrograms) {
            nResult = getHdr32_phoff() + nIndex * sizeof(XELF_DEF::Elf32_Phdr);
        }
    }

    return nResult;
}

qint64 XELF::getPhdrSize()
{
    quint64 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = sizeof(XELF_DEF::Elf64_Phdr);
    } else {
        nResult = sizeof(XELF_DEF::Elf32_Phdr);
    }

    return nResult;
}

qint32 XELF::getSectionIndexByName(const QString &sSectionName)
{
    qint32 nResult = -1;

    quint32 nNumberOfSections = getNumberOfSections();

    if (is64()) {
        for (quint32 i = 0; i < nNumberOfSections; i++) {
            quint32 nCurrentNameIndex = getElf64_Shdr(i).sh_name;

            if (getStringFromMainSection(nCurrentNameIndex) == sSectionName) {
                nResult = i;
                break;
            }
        }
    } else {
        for (quint32 i = 0; i < nNumberOfSections; i++) {
            quint32 nCurrentNameIndex = getElf32_Shdr(i).sh_name;

            if (getStringFromMainSection(nCurrentNameIndex) == sSectionName) {
                nResult = i;
                break;
            }
        }
    }

    return nResult;
}

qint32 XELF::getSectionIndexByName(const QString &sSectionName, QList<SECTION_RECORD> *pListSectionRecords)
{
    qint32 nResult = -1;

    qint32 nNumberOfSections = pListSectionRecords->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        if (pListSectionRecords->at(i).sName == sSectionName) {
            nResult = i;
            break;
        }
    }

    return nResult;
}

QByteArray XELF::getSectionByName(const QString &sSectionName)
{
    QByteArray baResult;

    quint32 nIndex = getSectionIndexByName(sSectionName);

    if (nIndex != (quint32)-1) {
        baResult = getSection(nIndex);
    }

    return baResult;
}

XBinary::OS_STRING XELF::getProgramInterpreterName()
{
    QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(1000);

    return getProgramInterpreterName(&listProgramHeaders);
}

XBinary::OS_STRING XELF::getProgramInterpreterName(QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    OS_STRING result = {};

    QList<XELF_DEF::Elf_Phdr> listInterps = _getPrograms(pListProgramHeaders, XELF_DEF::S_PT_INTERP);

    if (listInterps.count()) {
        result = getOsAnsiString(listInterps.at(0).p_offset, listInterps.at(0).p_filesz);
    }

    return result;
}

XBinary::OS_STRING XELF::getProgramInterpreterName(QList<SECTION_RECORD> *pListSectionRecords)
{
    OS_STRING result = {};

    QList<SECTION_RECORD> listInterps = _getSectionRecords(pListSectionRecords, ".interp");

    if (listInterps.count()) {
        result = getOsAnsiString(listInterps.at(0).nOffset, listInterps.at(0).nSize);
    }

    return result;
}

QList<QString> XELF::getCommentStrings(QList<SECTION_RECORD> *pListSectionRecords)
{
    // TODO Optimize
    return getCommentStrings(getSectionIndexByName(".comment", pListSectionRecords));
}

QList<QString> XELF::getCommentStrings(qint32 nSection)
{
    return getStringsFromSection(nSection).values();
}

QList<XELF::NOTE> XELF::getNotes()
{
    QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(1000);

    return getNotes(&listProgramHeaders);
}

// QString XELF::getCompatibleKernelVersion()
//{
//     QString sResult;

//    QByteArray baData=getSectionByName(".note.ABI-tag");
//    bool bIsBigEndian=isBigEndian();
//    NOTE note=getNote(baData,bIsBigEndian);

//    if((note.nType==1)&&(note.name=="GNU"))
//    {
//        quint32 kv[4];
//        kv[0]=_read_uint32(note.desc.data()+0,bIsBigEndian);
//        kv[1]=_read_uint32(note.desc.data()+4,bIsBigEndian);
//        kv[2]=_read_uint32(note.desc.data()+8,bIsBigEndian);
//        kv[3]=_read_uint32(note.desc.data()+12,bIsBigEndian);

//        if(kv[0]==0)
//        {
//            sResult=QString("%1.%2.%3").arg(QString::number(kv[1]),QString::number(kv[2]),QString::number(kv[3]));
//        }
//    }

//    return sResult;
//}

QList<XELF::NOTE> XELF::getNotes(QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    QList<NOTE> listResult;

    QList<XELF_DEF::Elf_Phdr> listNotes = _getPrograms(pListProgramHeaders, XELF_DEF::S_PT_NOTE);

    bool bIsBigEndian = isBigEndian();

    qint32 nNumberOfNotes = listNotes.count();

    for (qint32 i = 0; i < nNumberOfNotes; i++) {
        // TODO Image
        qint64 nOffset = listNotes.at(i).p_offset;
        qint64 nSize = _xelfClampSize(nOffset, (qint64)listNotes.at(i).p_filesz, getSize());

        if (nSize > 0) {
            listResult.append(_getNotes(nOffset, nSize, bIsBigEndian));
        }
    }

    return listResult;
}

QList<XELF::NOTE> XELF::getNotes(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    QList<NOTE> listResult;

    QList<XELF_DEF::Elf_Shdr> listNotes = _getSections(pListSectionHeaders, XELF_DEF::S_SHT_NOTE);

    bool bIsBigEndian = isBigEndian();

    qint32 nNumberOfNotes = listNotes.count();

    for (qint32 i = 0; i < nNumberOfNotes; i++) {
        // TODO Image
        qint64 nOffset = listNotes.at(i).sh_offset;
        qint64 nSize = _xelfClampSize(nOffset, (qint64)listNotes.at(i).sh_size, getSize());

        if (nSize > 0) {
            listResult.append(_getNotes(nOffset, nSize, bIsBigEndian));
        }
    }

    return listResult;
}

QList<XELF::NOTE> XELF::_getNotes(qint64 nOffset, qint64 nSize, bool bIsBigEndian)
{
    QList<NOTE> listResult;

    qint32 nNumberOfRecords = 0;

    while (nSize > 0) {
        NOTE note = _readNote(nOffset, nSize, bIsBigEndian);

        if (note.nSize) {
            listResult.append(note);

            nOffset += note.nSize;
            nSize -= note.nSize;
        } else {
            break;
        }

        nNumberOfRecords++;

        if (nNumberOfRecords > 1000) {
            break;
        }
    }

    return listResult;
}

XELF::NOTE XELF::_readNote(qint64 nOffset, qint64 nSize, bool bIsBigEndian)
{
    NOTE result = {};

    if (nSize >= 12) {
        quint32 nNameLength = read_uint32(nOffset + 0, bIsBigEndian);
        quint32 nDescLength = read_uint32(nOffset + 4, bIsBigEndian);
        quint32 nType = read_uint32(nOffset + 8, bIsBigEndian);

        // 64-bit arithmetic: n_namesz / n_descsz near 0xFFFFFFFF must not wrap
        qint64 nNoteSize = 12 + (((qint64)nNameLength + 3) & ~((qint64)3)) + (((qint64)nDescLength + 3) & ~((qint64)3));

        if (nSize >= nNoteSize) {
            result.nOffset = nOffset;
            result.nSize = nNoteSize;
            result.nType = nType;

            if (nNameLength >= 1) {
                result.sName = read_ansiString(nOffset + 12, nNameLength - 1);
            }

            result.nDataOffset = nOffset + 12 + (((qint64)nNameLength + 3) & ~((qint64)3));
            result.nDataSize = nDescLength;
        }
    }

    return result;
}

bool XELF::isNotePresent(const QString &sName)
{
    QList<XELF::NOTE> listNotes = getNotes();

    return isNotePresent(&listNotes, sName);
}

bool XELF::isNotePresent(QList<NOTE> *pListNotes, const QString &sName)
{
    bool bResult = false;

    qint32 nNumberOfNotes = pListNotes->count();

    for (qint32 i = 0; i < nNumberOfNotes; i++) {
        if (pListNotes->at(i).sName == sName) {
            bResult = true;
            break;
        }
    }

    return bResult;
}

XELF::NOTE XELF::getNote(QList<NOTE> *pListNotes, const QString &sName)
{
    NOTE result = {};

    for (qint32 i = 0; i < pListNotes->count(); i++) {
        if (pListNotes->at(i).sName == sName) {
            result = pListNotes->at(i);
            break;
        }
    }

    return result;
}

bool XELF::isNotePresent(quint32 nType)
{
    QList<XELF::NOTE> listNotes = getNotes();

    return isNotePresent(&listNotes, nType);
}

bool XELF::isNotePresent(QList<NOTE> *pListNotes, quint32 nType)
{
    bool bResult = false;

    qint32 nNumberOfNotes = pListNotes->count();

    for (qint32 i = 0; i < nNumberOfNotes; i++) {
        if (pListNotes->at(i).nType == nType) {
            bResult = true;
            break;
        }
    }

    return bResult;
}

XELF::NOTE XELF::getNote(QList<NOTE> *pListNotes, quint32 nType)
{
    NOTE result = {};

    for (qint32 i = 0; i < pListNotes->count(); i++) {
        if (pListNotes->at(i).nType == nType) {
            result = pListNotes->at(i);
            break;
        }
    }

    return result;
}

bool XELF::isNotePresent(quint32 nType, const QString &sName)
{
    QList<XELF::NOTE> listNotes = getNotes();

    return isNotePresent(&listNotes, nType, sName);
}

bool XELF::isNotePresent(QList<NOTE> *pListNotes, quint32 nType, const QString &sName)
{
    bool bResult = false;

    qint32 nNumberOfNotes = pListNotes->count();

    for (qint32 i = 0; i < nNumberOfNotes; i++) {
        if ((pListNotes->at(i).nType == nType) && (pListNotes->at(i).sName == sName)) {
            bResult = true;
            break;
        }
    }

    return bResult;
}

XELF::NOTE XELF::getNote(QList<NOTE> *pListNotes, quint32 nType, const QString &sName)
{
    NOTE result = {};

    for (qint32 i = 0; i < pListNotes->count(); i++) {
        if ((pListNotes->at(i).nType == nType) && (pListNotes->at(i).sName == sName)) {
            result = pListNotes->at(i);
            break;
        }
    }

    return result;
}

QList<XELF::TAG_STRUCT> XELF::getTagStructs()
{
    _MEMORY_MAP memoryMap = getMemoryMap();
    QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(1000);

    return getTagStructs(&listProgramHeaders, &memoryMap);
}

QList<XELF::TAG_STRUCT> XELF::getTagStructs(QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders, XBinary::_MEMORY_MAP *pMemoryMap)
{
    QList<TAG_STRUCT> listResult;

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    QList<XELF_DEF::Elf_Phdr> listTags = _getPrograms(pListProgramHeaders, XELF_DEF::S_PT_DYNAMIC);

    qint32 nNumberOfTags = listTags.count();

    for (qint32 i = 0; i < nNumberOfTags; i++) {
        qint64 nOffset = listTags.at(i).p_offset;  //  Check image
        qint64 nSize = listTags.at(i).p_filesz;

        if (isOffsetAndSizeValid(pMemoryMap, nOffset, nSize)) {
            listResult.append(_getTagStructs(nOffset, nSize, bIs64, bIsBigEndian));
        }
    }

    return listResult;
}

QList<XELF::TAG_STRUCT> XELF::_getTagStructs(qint64 nOffset, qint64 nSize, bool bIs64, bool bIsBigEndian)
{
    QList<TAG_STRUCT> listResult;

    qint64 nEntrySize = bIs64 ? 16 : 8;

    while (nSize >= nEntrySize) {
        TAG_STRUCT tagStruct = {};
        tagStruct.nOffset = nOffset;

        if (bIs64) {
            tagStruct.nTag = read_int64(nOffset, bIsBigEndian);
            tagStruct.nValue = read_int64(nOffset + 8, bIsBigEndian);
            nOffset += 16;
            nSize -= 16;
        } else {
            tagStruct.nTag = read_int32(nOffset, bIsBigEndian);
            tagStruct.nValue = read_int32(nOffset + 4, bIsBigEndian);
            nOffset += 8;
            nSize -= 8;
        }

        if (tagStruct.nTag) {
            listResult.append(tagStruct);
        } else {
            break;
        }
    }

    return listResult;
}

QList<XELF::TAG_STRUCT> XELF::_getTagStructs(QList<XELF::TAG_STRUCT> *pListTagStructs, qint64 nTag)
{
    QList<TAG_STRUCT> listResult;

    qint32 nNumberOfTags = pListTagStructs->count();

    for (qint32 i = 0; i < nNumberOfTags; i++) {
        if (pListTagStructs->at(i).nTag == nTag) {
            listResult.append(pListTagStructs->at(i));
        }
    }

    return listResult;
}

qint64 XELF::getDynamicArraySize()
{
    quint64 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = 16;  // TODO defs
    } else {
        nResult = 8;  // TODO defs
    }

    return nResult;
}

qint64 XELF::getDynamicArrayTag(qint64 nOffset)
{
    qint64 nResult = 0;

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        nResult = read_int64(nOffset, bIsBigEndian);
    } else {
        nResult = read_int32(nOffset, bIsBigEndian);
    }

    return nResult;
}

qint64 XELF::getDynamicArrayValue(qint64 nOffset)
{
    qint64 nResult = 0;

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        nResult = read_int64(nOffset + 8, bIsBigEndian);
    } else {
        nResult = read_int32(nOffset + 4, bIsBigEndian);
    }

    return nResult;
}

void XELF::setDynamicArrayTag(qint64 nOffset, qint64 nValue)
{
    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        write_int64(nOffset, nValue, bIsBigEndian);
    } else {
        write_int32(nOffset, (qint32)nValue, bIsBigEndian);
    }
}

void XELF::setDynamicArrayValue(qint64 nOffset, qint64 nValue)
{
    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        write_int64(nOffset + 8, nValue, bIsBigEndian);
    } else {
        write_int32(nOffset + 4, (qint32)nValue, bIsBigEndian);
    }
}

XBinary::OFFSETSIZE XELF::getStringTable()
{
    _MEMORY_MAP memoryMap = getMemoryMap();
    QList<TAG_STRUCT> listStructs = getTagStructs();

    return getStringTable(&memoryMap, &listStructs);
}

XBinary::OFFSETSIZE XELF::getStringTable(XBinary::_MEMORY_MAP *pMemoryMap, QList<XELF::TAG_STRUCT> *pListTagStructs)
{
    OFFSETSIZE osResult = {};

    QList<TAG_STRUCT> listStrTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRTAB);
    QList<TAG_STRUCT> listStrSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRSZ);

    if (listStrTab.count() && listStrSize.count()) {
        qint64 nOffset = addressToOffset(pMemoryMap, listStrTab.at(0).nValue);
        qint64 nSize = listStrSize.at(0).nValue;

        if (isOffsetAndSizeValid(pMemoryMap, nOffset, nSize)) {
            osResult.nOffset = nOffset;
            osResult.nSize = nSize;
        }
    }

    return osResult;
}

QList<QString> XELF::getLibraries()
{
    _MEMORY_MAP memoryMap = getMemoryMap();
    QList<TAG_STRUCT> listTagStructs = getTagStructs();

    return getLibraries(&memoryMap, &listTagStructs);
}

QList<QString> XELF::getLibraries(_MEMORY_MAP *pMemoryMap, QList<XELF::TAG_STRUCT> *pList)
{
    QList<QString> listResult;

    QList<TAG_STRUCT> listNeeded = _getTagStructs(pList, XELF_DEF::S_DT_NEEDED);

    OFFSETSIZE osStringTable = getStringTable(pMemoryMap, pList);

    if (osStringTable.nSize) {
        qint64 nOffset = osStringTable.nOffset;

        QByteArray baSection = read_array(nOffset, osStringTable.nSize);

        qint64 nSectionTableSize = baSection.size();

        qint32 nNumberOfNeededs = listNeeded.count();

        for (qint32 i = 0; i < nNumberOfNeededs; i++) {
            qint64 nValue = listNeeded.at(i).nValue;

            if ((nValue >= 0) & (nValue < nSectionTableSize)) {
                QString sLibrary = baSection.data() + nValue;

                listResult.append(sLibrary);
            }
        }
    }

    return listResult;
}

bool XELF::isImportPresent()
{
    return (getLibraries().count() > 0);
}

bool XELF::isExportPresent()
{
    return (getType() == TYPE_DYN) && isSectionNamePresent(".dynsym");
}

bool XELF::isSymbolsPresent()
{
    return isSectionNamePresent(".symtab") || isSectionNamePresent(".dynsym");
}

QVector<XBinary::XSYMBOL_STRUCT> XELF::_getSymbolStructs()
{
    QVector<XSYMBOL_STRUCT> listResult;

    QList<XELF_DEF::Elf_Shdr> listShdrs = getElf_ShdrList(-1);

    qint32 nSymSection = -1;

    for (qint32 i = 0; i < listShdrs.count(); i++) {
        if (listShdrs.at(i).sh_type == XELF_DEF::S_SHT_SYMTAB) {
            nSymSection = i;
            break;
        }
    }

    if (nSymSection == -1) {
        for (qint32 i = 0; i < listShdrs.count(); i++) {
            if (listShdrs.at(i).sh_type == XELF_DEF::S_SHT_DYNSYM) {
                nSymSection = i;
                break;
            }
        }
    }

    if (nSymSection != -1) {
        const XELF_DEF::Elf_Shdr &symShdr = listShdrs.at(nSymSection);

        qint64 nStringTableOffset = -1;
        qint64 nStringTableSize = 0;

        if (symShdr.sh_link < (quint32)listShdrs.count()) {
            const XELF_DEF::Elf_Shdr &strShdr = listShdrs.at((qint32)symShdr.sh_link);
            nStringTableOffset = (qint64)strShdr.sh_offset;
            nStringTableSize = (qint64)strShdr.sh_size;
        }

        QList<XELF_DEF::Elf_Sym> listSymbols = getElf_SymList((qint64)symShdr.sh_offset, (qint64)symShdr.sh_size);

        qint64 nEntrySize = is64() ? sizeof(XELF_DEF::Elf64_Sym) : sizeof(XELF_DEF::Elf32_Sym);

        qint32 nNumberOfSymbols = listSymbols.count();

        for (qint32 i = 0; i < nNumberOfSymbols; i++) {
            const XELF_DEF::Elf_Sym &symbol = listSymbols.at(i);

            QString sName;

            if ((symbol.st_name != 0) && (nStringTableOffset >= 0)) {
                sName = getStringFromIndex(nStringTableOffset, nStringTableSize, symbol.st_name);
            }

            XSYMBOL_STRUCT record = {};
            record.nOffset = (qint64)symShdr.sh_offset + (qint64)i * nEntrySize;
            record.nSize = (qint64)symbol.st_size;
            record.nAddress = (XADDR)symbol.st_value;
            record.sName = sName;

            if (symbol.st_shndx == XELF_DEF::S_SHN_UNDEF) {
                record.symbolType = SYMBOL_TYPE_IMPORT;
            } else if (S_ELF32_ST_BIND(symbol.st_info) != 0) {  // not STB_LOCAL
                record.symbolType = SYMBOL_TYPE_EXPORT;
            } else {
                record.symbolType = SYMBOL_TYPE_LABEL;
            }

            listResult.append(record);
        }
    }

    return listResult;
}

QVector<XBinary::XSYMBOL_STRUCT> XELF::getSymbolStructs()
{
    return _getSymbolStructs();
}

QVector<XBinary::XIMPORT_STRUCT> XELF::getImportStructs()
{
    QVector<XIMPORT_STRUCT> listResult;

    QVector<XSYMBOL_STRUCT> listSymbols = _getSymbolStructs();

    qint32 nNumberOfSymbols = listSymbols.count();

    for (qint32 i = 0; i < nNumberOfSymbols; i++) {
        const XSYMBOL_STRUCT &symbol = listSymbols.at(i);

        if ((symbol.symbolType == SYMBOL_TYPE_IMPORT) && (!symbol.sName.isEmpty())) {
            XIMPORT_STRUCT record = {};
            record.nOffset = symbol.nOffset;
            record.nSize = symbol.nSize;
            record.nAddress = symbol.nAddress;
            record.sFunction = symbol.sName;
            record.nOrdinal = -1;

            listResult.append(record);
        }
    }

    return listResult;
}

QVector<XBinary::XEXPORT_STRUCT> XELF::getExportStructs()
{
    QVector<XEXPORT_STRUCT> listResult;

    QVector<XSYMBOL_STRUCT> listSymbols = _getSymbolStructs();

    qint32 nNumberOfSymbols = listSymbols.count();

    for (qint32 i = 0; i < nNumberOfSymbols; i++) {
        const XSYMBOL_STRUCT &symbol = listSymbols.at(i);

        if ((symbol.symbolType == SYMBOL_TYPE_EXPORT) && (!symbol.sName.isEmpty())) {
            XEXPORT_STRUCT record = {};
            record.nOffset = symbol.nOffset;
            record.nSize = symbol.nSize;
            record.nAddress = symbol.nAddress;
            record.sFunction = symbol.sName;
            record.nOrdinal = -1;

            listResult.append(record);
        }
    }

    return listResult;
}

XBinary::OS_STRING XELF::getRunPath()
{
    _MEMORY_MAP memoryMap = getMemoryMap();
    QList<TAG_STRUCT> listTagStructs = getTagStructs();

    return getRunPath(&memoryMap, &listTagStructs);
}

XBinary::OS_STRING XELF::getRunPath(XBinary::_MEMORY_MAP *pMemoryMap, QList<XELF::TAG_STRUCT> *pListTagStructs)
{
    OS_STRING result = {};

    QList<TAG_STRUCT> listRunPath = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RUNPATH);
    QList<TAG_STRUCT> listStrTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRTAB);
    QList<TAG_STRUCT> listStrSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRSZ);

    if (listStrTab.count() && listStrSize.count() && listRunPath.count()) {
        qint64 nOffset = addressToOffset(pMemoryMap, listStrTab.at(0).nValue);
        qint64 nSize = listStrSize.at(0).nValue;
        qint64 nRunPath = listRunPath.at(0).nValue;

        if ((nRunPath >= 0) & (nRunPath < nSize)) {
            result.nOffset = nOffset + nRunPath;
            result.sString = read_ansiString(result.nOffset);
            result.nSize = result.sString.length();
        }
    }

    return result;
}

QList<XBinary::MAPMODE> XELF::getMapModesList()
{
    QList<MAPMODE> listResult;

    listResult.append(MAPMODE_SEGMENTS);
    listResult.append(MAPMODE_SECTIONS);

    return listResult;
}

QMap<quint64, QString> XELF::getDynamicTags(const QString &sArch)
{
    QMap<quint64, QString> mapResult =
        XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_DynamicTags_Base, sizeof(_TABLE_XELF_DynamicTags_Base) / sizeof(XBinary::XIDSTRING), PREFIX_DT);

    XBinary::XIDSTRING *pArchTable = _TABLE_XELF_DynamicTags_SPARC;
    qint32 nArchCount = sizeof(_TABLE_XELF_DynamicTags_SPARC) / sizeof(XBinary::XIDSTRING);

    if (sArch == "MIPS") {
        pArchTable = _TABLE_XELF_DynamicTags_MIPS;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_MIPS) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nArchCount; i++) {
        mapResult.insert(pArchTable[i].nID, PREFIX_DT + "_" + pArchTable[i].sString);
    }

    {
        qint32 nCount = sizeof(_TABLE_XELF_DynamicTags_Tail) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_DynamicTags_Tail[i].nID, PREFIX_DT + "_" + _TABLE_XELF_DynamicTags_Tail[i].sString);
        }
    }

    return mapResult;
}

QMap<quint64, QString> XELF::getDynamicTagsS(const QString &sArch)
{
    QMap<quint64, QString> mapResult = XBinary::XIDSTRING_createMap(_TABLE_XELF_DynamicTags_Base, sizeof(_TABLE_XELF_DynamicTags_Base) / sizeof(XBinary::XIDSTRING));

    XBinary::XIDSTRING *pArchTable = _TABLE_XELF_DynamicTags_SPARC;
    qint32 nArchCount = sizeof(_TABLE_XELF_DynamicTags_SPARC) / sizeof(XBinary::XIDSTRING);

    if (sArch == "MIPS") {
        pArchTable = _TABLE_XELF_DynamicTags_MIPS;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_MIPS) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; i < nArchCount; i++) {
        mapResult.insert(pArchTable[i].nID, pArchTable[i].sString);
    }

    {
        qint32 nCount = sizeof(_TABLE_XELF_DynamicTags_Tail) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            mapResult.insert(_TABLE_XELF_DynamicTags_Tail[i].nID, _TABLE_XELF_DynamicTags_Tail[i].sString);
        }
    }

    return mapResult;
}

XBinary::_MEMORY_MAP XELF::getMemoryMap(MAPMODE mapMode, PDSTRUCT *pPdStruct)
{
    Q_UNUSED(pPdStruct)

    // TODO Check alignment!
    XBinary::_MEMORY_MAP result = {};

    qint32 nIndex = 0;

    result.mode = getMode();
    if (result.mode == MODE_64) {
        result.fileType = FT_ELF64;
    } else {
        result.fileType = FT_ELF32;
    }

    result.sArch = getArch();
    result.endian = getEndian();
    result.sType = getTypeAsString();
    // XADDR _nModuleAddress = getModuleAddress();
    result.nModuleAddress = getModuleAddress();
    result.nBinarySize = getSize();

    qint64 nMaxUsedOffset = 0;
    XADDR nMinUsedAddress = 0;
    XADDR nMaxUsedAddress = 0;

    if ((mapMode == MAPMODE_UNKNOWN) || (mapMode == MAPMODE_SEGMENTS)) {
        QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(1000);
        QList<XELF_DEF::Elf_Phdr> listSegments = _getPrograms(&listProgramHeaders, XELF_DEF::S_PT_LOAD);

        //    bool bIs64=is64();
        qint32 nNumberOfSegments = listSegments.count();

        if (nNumberOfSegments) {
            nMinUsedAddress = listSegments.at(0).p_vaddr;
        }

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            QString sName = QString("%1(%2)").arg(QString("PT_LOAD")).arg(QString::number(i));

            quint64 nVirtualAlign = listSegments.at(i).p_align;  // TODO Check!

            if (nVirtualAlign <= 1) {
                nVirtualAlign = 1;
            }
            //        quint64 nFileAlign=0x1; // TODO Check!!!
            quint64 nFileAlign = nVirtualAlign;
            XADDR nVirtualAddress = S_ALIGN_DOWN64(listSegments.at(i).p_vaddr, nVirtualAlign);
            qint64 nFileOffset = S_ALIGN_DOWN64(listSegments.at(i).p_offset, nFileAlign);

            qint64 nVirtualDelta = listSegments.at(i).p_vaddr - nVirtualAddress;
            qint64 nFileDelta = listSegments.at(i).p_offset - nFileOffset;

            qint64 nVirtualSize = S_ALIGN_UP64(nVirtualDelta + listSegments.at(i).p_memsz, nVirtualAlign);
            qint64 nFileSize = S_ALIGN_UP64(nFileDelta + listSegments.at(i).p_filesz, nFileAlign);

            if (nFileOffset + nFileSize > result.nBinarySize) {
                nFileSize = result.nBinarySize - nFileOffset;
            }

            if (nFileSize < 0) {
                nFileSize = 0;
            }

            // Padding
            if (nVirtualDelta) {
                if (nVirtualDelta > nFileDelta) {
                    XBinary::_MEMORY_RECORD record = {};

                    record.filePart = FILEPART_SEGMENT;
                    record.nAddress = nVirtualAddress;
                    record.nSize = nVirtualDelta - nFileDelta;
                    record.nOffset = -1;
                    record.nIndex = nIndex++;
                    record.bIsVirtual = true;
                    record.sName = sName;

                    result.listRecords.append(record);
                }

                if (nVirtualDelta >= nFileDelta) {
                    XBinary::_MEMORY_RECORD record = {};

                    record.filePart = FILEPART_SEGMENT;
                    record.nAddress = nVirtualAddress + nVirtualDelta - nFileDelta;
                    record.nSize = nFileDelta;
                    record.nOffset = nFileOffset;
                    record.nIndex = nIndex++;
                    record.bIsVirtual = false;
                    record.sName = sName;

                    result.listRecords.append(record);
                }
            }

            // Main
            {
                XBinary::_MEMORY_RECORD record = {};

                record.filePart = FILEPART_SEGMENT;
                record.nAddress = listSegments.at(i).p_vaddr;
                record.nSize = listSegments.at(i).p_filesz;
                record.nOffset = listSegments.at(i).p_offset;
                record.nIndex = nIndex++;
                record.bIsVirtual = false;
                record.sName = sName;

                result.listRecords.append(record);
            }

            // padding
            if ((nFileOffset + nFileSize) - (listSegments.at(i).p_offset + listSegments.at(i).p_filesz) > 0) {
                XBinary::_MEMORY_RECORD record = {};

                record.filePart = FILEPART_SEGMENT;
                record.nSize = (nFileOffset + nFileSize) - (listSegments.at(i).p_offset + listSegments.at(i).p_filesz);
                record.nAddress = listSegments.at(i).p_vaddr + listSegments.at(i).p_filesz;

                record.nOffset = listSegments.at(i).p_offset + listSegments.at(i).p_filesz;
                record.nIndex = nIndex++;
                record.bIsVirtual = false;
                record.sName = sName;

                result.listRecords.append(record);
            }

            // padding
            if (nVirtualSize - nFileSize > 0) {
                XBinary::_MEMORY_RECORD record = {};

                record.filePart = FILEPART_SEGMENT;
                record.nSize = nVirtualSize - nFileSize;
                record.nAddress = (nVirtualAddress + nVirtualSize) - record.nSize;

                record.nOffset = -1;
                record.nIndex = nIndex++;
                record.bIsVirtual = true;
                record.sName = sName;

                result.listRecords.append(record);
            }

            nMaxUsedOffset = qMax(nMaxUsedOffset, nFileOffset + nFileSize);
            nMinUsedAddress = qMin(nVirtualAddress, nMinUsedAddress);
            nMaxUsedAddress = qMax(nVirtualAddress + nVirtualSize, nMaxUsedAddress);
        }
    } else if (mapMode == MAPMODE_SECTIONS) {
        bool bIs64 = (result.mode == MODE_64);

        qint32 nStringTableSection = getSectionStringTable(bIs64);
        QByteArray baStringTable = getSection(nStringTableSection);
        QList<XELF_DEF::Elf_Shdr> listSections = getElf_ShdrList(1000);
        QList<SECTION_RECORD> listSectionRecords = getSectionRecords(&listSections, isImage(), &baStringTable);

        qint32 nNumberOfSections = listSectionRecords.count();

        if (nNumberOfSections) {
            nMinUsedAddress = listSectionRecords.at(0).nAddress;
        }

        for (qint32 i = 0; i < nNumberOfSections; i++) {
            QString sSectionName = listSectionRecords.at(i).sName;

            XBinary::_MEMORY_RECORD record = {};

            record.filePart = FILEPART_REGION;
            record.nSize = listSectionRecords.at(i).nSize;

            if (record.nSize != 0) {
                record.nOffset = listSectionRecords.at(i).nOffset;
            } else {
                record.nOffset = -1;
                record.bIsVirtual = true;
            }

            if (listSectionRecords.at(i).nAddress != 0) {
                record.nAddress = listSectionRecords.at(i).nAddress;
            } else {
                record.nAddress = (XADDR)-1;
            }

            record.nIndex = nIndex++;
            record.sName = sSectionName;

            result.listRecords.append(record);

            nMaxUsedOffset = qMax(nMaxUsedOffset, listSectionRecords.at(i).nOffset + listSectionRecords.at(i).nSize);
            nMinUsedAddress = qMin(listSectionRecords.at(i).nAddress, nMinUsedAddress);
            nMaxUsedAddress = qMax(listSectionRecords.at(i).nAddress + listSectionRecords.at(i).nSize, nMaxUsedAddress);
        }
    }

    result.nImageSize = nMaxUsedAddress - nMinUsedAddress;

    qint64 nFixAddressDelta = getModuleAddress() - nMinUsedAddress;

    if (result.fileType == FT_ELF64) {
        result.nEntryPointAddress = getHdr64_entry() + nFixAddressDelta;
    } else {
        result.nEntryPointAddress = getHdr32_entry() + nFixAddressDelta;
    }

    qint32 _nNumberOfRecords = result.listRecords.count();

    for (qint32 i = 0; i < _nNumberOfRecords; i++) {
        result.listRecords[i].nAddress += nFixAddressDelta;
    }

    qint64 nMaxSectionOffset = nMaxUsedOffset;

    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(100);

    qint32 nNumberOfSections = listSectionHeaders.count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        nMaxSectionOffset = qMax(nMaxSectionOffset, (qint64)(listSectionHeaders.at(i).sh_offset + listSectionHeaders.at(i).sh_size));
    }

    qint64 nNoLoadableSize = result.nBinarySize - nMaxUsedOffset;

    if (nNoLoadableSize > 0) {
        XBinary::_MEMORY_RECORD record = {};

        record.filePart = FILEPART_OVERLAY;
        record.sName = tr("Overlay");
        // TODO Section number!
        // TODO virtual sections!
        record.nAddress = (XADDR)-1;
        record.nSize = nNoLoadableSize;
        record.nOffset = nMaxUsedOffset;
        record.nIndex = nIndex++;

        result.listRecords.append(record);
    }

    return result;
}

qint64 XELF::getEntryPointOffset(_MEMORY_MAP *pMemoryMap)
{
    return addressToOffset(pMemoryMap, pMemoryMap->nEntryPointAddress);
}

QList<XELF::SECTION_RECORD> XELF::getSectionRecords(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders, bool bIsImage, QByteArray *pbaSectionTable)
{
    QList<SECTION_RECORD> listRecords;

    qint32 nNumberOfSections = pListSectionHeaders->count();
    quint32 nSectionTableSize = pbaSectionTable->size();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        SECTION_RECORD record = {};

        record.nSize = pListSectionHeaders->at(i).sh_size;
        record.nFlags = pListSectionHeaders->at(i).sh_flags;
        record.nAddress = pListSectionHeaders->at(i).sh_addr;

        if (bIsImage) {
            record.nOffset = pListSectionHeaders->at(i).sh_addr;
        } else {
            record.nOffset = pListSectionHeaders->at(i).sh_offset;
        }

        if (pListSectionHeaders->at(i).sh_name < nSectionTableSize) {
            record.sName = pbaSectionTable->data() + pListSectionHeaders->at(i).sh_name;
        }

        listRecords.append(record);
    }

    return listRecords;
}

bool XELF::isSectionNamePresent(const QString &sSectionName)
{
    bool bIs64 = is64();
    quint16 nStringTableSection = getSectionStringTable(bIs64);
    QByteArray baStringTable = getSection(nStringTableSection);
    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(100);

    QList<SECTION_RECORD> listSectionRecords = getSectionRecords(&listSectionHeaders, isImage(), &baStringTable);

    return isSectionNamePresent(sSectionName, &listSectionRecords);
}

bool XELF::isSectionNamePresent(const QString &sSectionName, QList<XELF::SECTION_RECORD> *pListSectionRecords)
{
    bool bResult = false;

    qint32 nNumberOfSections = pListSectionRecords->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        if (pListSectionRecords->at(i).sName == sSectionName) {
            bResult = true;
            break;
        }
    }

    return bResult;
}

qint32 XELF::getSectionNumber(const QString &sSectionName)
{
    bool bIs64 = is64();
    quint16 nStringTableSection = getSectionStringTable(bIs64);
    QByteArray baStringTable = getSection(nStringTableSection);
    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(100);

    QList<SECTION_RECORD> listSectionRecords = getSectionRecords(&listSectionHeaders, isImage(), &baStringTable);

    return getSectionNumber(sSectionName, &listSectionRecords);
}

qint32 XELF::getSectionNumber(const QString &sSectionName, QList<XELF::SECTION_RECORD> *pListSectionRecords)
{
    qint32 nResult = -1;

    qint32 nNumberOfSections = pListSectionRecords->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        if (pListSectionRecords->at(i).sName == sSectionName) {
            nResult = i;
            break;
        }
    }

    return nResult;
}

XBinary::MODE XELF::getMode()
{
    MODE result = MODE_32;

    quint8 ident = getIdent_class();

    if (ident == XELF_DEF::S_ELFCLASS32) {
        result = MODE_32;
    } else if (ident == XELF_DEF::S_ELFCLASS64) {
        result = MODE_64;
    }

    return result;
}

QString XELF::getArch()
{
    return getMachinesS().value(getHdr32_machine(), tr("Unknown"));
}

qint32 XELF::getType()
{
    qint32 nResult = TYPE_UNKNOWN;

    quint16 nType = 0;

    if (is64()) {
        nType = getHdr64_type();
    } else {
        nType = getHdr32_type();
    }

    if (nType == XELF_DEF::S_ET_REL) {
        nResult = TYPE_REL;
    } else if (nType == XELF_DEF::S_ET_EXEC) {
        nResult = TYPE_EXEC;
    } else if (nType == XELF_DEF::S_ET_DYN) {
        nResult = TYPE_DYN;
    } else if (nType == XELF_DEF::S_ET_CORE) {
        nResult = TYPE_CORE;
    } else if (nType == XELF_DEF::S_ET_NUM) {
        nResult = TYPE_NUM;
    }

    return nResult;
}

XBinary::FT XELF::getFileType()
{
    FT result = FT_ELF32;

    MODE mode = getMode();

    if (mode == MODE_32) {
        result = FT_ELF32;
    } else if (mode == MODE_64) {
        result = FT_ELF64;
    }

    return result;
}

QString XELF::typeIdToString(qint32 nType)
{
    QString sResult = tr("Unknown");

    switch (nType) {
        case TYPE_UNKNOWN: sResult = tr("Unknown"); break;
        case TYPE_REL: sResult = QString("REL"); break;
        case TYPE_EXEC: sResult = QString("EXEC"); break;
        case TYPE_DYN: sResult = QString("DYN"); break;
        case TYPE_CORE: sResult = QString("CORE"); break;
        case TYPE_NUM: sResult = QString("NUM"); break;
    }

    return sResult;
}

XBinary::FILEFORMATINFO XELF::getFileFormatInfo(PDSTRUCT *pPdStruct)
{
    FILEFORMATINFO result = {};

    result.bIsValid = isValid(pPdStruct);

    if (result.bIsValid) {
        result.nSize = getSize();
        result.fileType = getFileType();
        result.sExt = getFileFormatExt();
        result.sVersion = getVersion();
        result.sInfo = getInfo();
        result.sArch = getArch();
        result.mode = getMode();
        result.sType = typeIdToString(getType());
        result.endian = getEndian();
        result.sMIME = getMIMEString();

        result.osName = OSNAME_UNIX;

        quint8 osabi = getIdent_osabi();

        if (osabi == XELF_DEF::S_ELFOSABI_HPUX) result.osName = OSNAME_HPUX;
        else if (osabi == XELF_DEF::S_ELFOSABI_NETBSD) result.osName = OSNAME_NETBSD;
        else if (osabi == XELF_DEF::S_ELFOSABI_LINUX) result.osName = OSNAME_LINUX;
        else if (osabi == XELF_DEF::S_ELFOSABI_SOLARIS) result.osName = OSNAME_SOLARIS;
        else if (osabi == XELF_DEF::S_ELFOSABI_AIX) result.osName = OSNAME_AIX;
        else if (osabi == XELF_DEF::S_ELFOSABI_IRIX) result.osName = OSNAME_IRIX;
        else if (osabi == XELF_DEF::S_ELFOSABI_FREEBSD) result.osName = OSNAME_FREEBSD;
        else if (osabi == XELF_DEF::S_ELFOSABI_TRU64) result.osName = OSNAME_TRU64;
        else if (osabi == XELF_DEF::S_ELFOSABI_MODESTO) result.osName = OSNAME_MODESTO;
        else if (osabi == XELF_DEF::S_ELFOSABI_OPENBSD) result.osName = OSNAME_OPENBSD;
        else if (osabi == XELF_DEF::S_ELFOSABI_OPENVMS) result.osName = OSNAME_OPENVMS;
        else if (osabi == XELF_DEF::S_ELFOSABI_NSK) result.osName = OSNAME_NSK;
        else if (osabi == XELF_DEF::S_ELFOSABI_AROS) result.osName = OSNAME_AROS;
        else if (osabi == XELF_DEF::S_ELFOSABI_FENIXOS) result.osName = OSNAME_FENIXOS;
        else if (osabi == XELF_DEF::S_ELFOSABI_OPENVOS) result.osName = OSNAME_OPENVOS;

        QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(100);
        QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(100);

        qint32 nStringTableSection = getSectionStringTable();
        QByteArray baStringTable = getSection(nStringTableSection);

        QList<SECTION_RECORD> listSectionRecords = XELF::getSectionRecords(&listSectionHeaders, isImage(), &baStringTable);

        QList<QString> listComments = getCommentStrings(&listSectionRecords);

        QList<NOTE> listNotes = getNotes(&listProgramHeaders);

        if (listNotes.count() == 0) {
            listNotes = getNotes(&listSectionHeaders);
        }

        QString sInterpteter = getProgramInterpreterName(&listProgramHeaders).sString;

        if (sInterpteter == "") {
            sInterpteter = getProgramInterpreterName(&listSectionRecords).sString;
        }

        XBinary::_MEMORY_MAP memoryMap = getMemoryMap();
        QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

        QList<QString> listLibraries = getLibraries(&memoryMap, &listTagStructs);

        if (result.osName == OSNAME_UNIX) {
            if (sInterpteter.contains("ld-elf.so")) {
                result.osName = OSNAME_FREEBSD;
            }
        }

        if (result.osName == OSNAME_UNIX) {
            if (sInterpteter.contains("linux")) {
                result.osName = OSNAME_LINUX;
            }
        }

        if (result.osName == OSNAME_UNIX) {
            if (sInterpteter.contains("ldqnx")) {
                result.osName = OSNAME_QNX;
            }
        }

        if (result.osName == OSNAME_UNIX) {
            if (sInterpteter.contains("uClibc")) {
                result.osName = OSNAME_MCLINUX;
            }
        }

        if ((result.osName == OSNAME_UNIX) || (result.osName == OSNAME_LINUX)) {
            qint32 nNumberOfComments = listComments.count();

            for (qint32 i = 0; i < nNumberOfComments; i++) {
                bool bFound = false;

                QString sComment = listComments.at(i);

                if (sComment.contains("Ubuntu") || sComment.contains("ubuntu")) {
                    result.osName = OSNAME_UBUNTULINUX;

                    if (sComment.contains("ubuntu1~")) {
                        result.sOsVersion = sComment.section("ubuntu1~", 1, -1).section(")", 0, 0);
                    }

                    bFound = true;
                } else if (sComment.contains("Debian") || sComment.contains("debian")) {
                    result.osName = OSNAME_DEBIANLINUX;

                    bFound = true;
                } else if (sComment.contains("StartOS")) {
                    result.osName = OSNAME_STARTOSLINUX;

                    bFound = true;
                } else if (sComment.contains("Gentoo")) {
                    result.osName = OSNAME_GENTOOLINUX;

                    bFound = true;
                } else if (sComment.contains("Alpine")) {
                    result.osName = OSNAME_ALPINELINUX;

                    bFound = true;
                } else if (sComment.contains("Wind River Linux")) {
                    result.osName = OSNAME_WINDRIVERLINUX;

                    bFound = true;
                } else if (sComment.contains("SuSE") || sComment.contains("SUSE Linux")) {
                    result.osName = OSNAME_SUSELINUX;

                    bFound = true;
                } else if (sComment.contains("Mandrakelinux") || sComment.contains("Linux-Mandrake") || sComment.contains("Mandrake Linux")) {
                    result.osName = OSNAME_MANDRAKELINUX;

                    bFound = true;
                } else if (sComment.contains("ASPLinux")) {
                    result.osName = OSNAME_ASPLINUX;

                    bFound = true;
                } else if (sComment.contains("Red Hat")) {
                    result.osName = OSNAME_REDHATLINUX;

                    bFound = true;
                } else if (sComment.contains("Hancom Linux")) {
                    result.osName = OSNAME_HANCOMLINUX;

                    bFound = true;
                } else if (sComment.contains("TurboLinux")) {
                    result.osName = OSNAME_TURBOLINUX;

                    bFound = true;
                } else if (sComment.contains("Vine Linux")) {
                    result.osName = OSNAME_VINELINUX;

                    bFound = true;
                }

                if (result.osName != OSNAME_LINUX) {
                    if (sComment.contains("SunOS")) {
                        result.osName = OSNAME_SUNOS;

                        if (sComment.contains("@(#)SunOS ")) {
                            result.sOsVersion = sComment.section("@(#)SunOS ", 1, -1);
                        }

                        bFound = true;
                    }
                }

                if (bFound) {
                    break;
                }
            }
        }

        if (result.osName == OSNAME_FREEBSD) {
            qint32 nNumberOfComments = listComments.count();

            for (qint32 i = 0; i < nNumberOfComments; i++) {
                bool bFound = false;

                QString sComment = listComments.at(i);

                if (sComment.contains("FreeBSD: release/")) {
                    result.sOsVersion = sComment.section("FreeBSD: release/", 1, -1).section("/", 0, 0);
                }

                if (bFound) {
                    break;
                }
            }
        }

        if (result.osName == OSNAME_UNIX) {
            if (isNotePresent(&listNotes, "Android")) {
                result.osName = OSNAME_ANDROID;
                NOTE note = getNote(&listNotes, "Android");

                if (note.nDataSize >= 4) {
                    quint32 nSDKVersion = read_uint32(note.nDataOffset);
                    result.sOsVersion = XBinary::getAndroidVersionFromApi(nSDKVersion);  // TODO
                }
            } else if ((XBinary::isStringInListPresent(&listLibraries, "liblog.so")) ||
                       ((sInterpteter == "system/bin/linker") || (sInterpteter == "system/bin/linker64"))) {
                result.osName = OSNAME_ANDROID;
            }
        }

        if (isNotePresent(&listNotes, 1, "GNU") && (getNote(&listNotes, 1, "GNU").nDataSize >= 16)) {
            NOTE note = getNote(&listNotes, 1, "GNU");

            quint32 nOS = read_uint32(note.nDataOffset, result.endian == ENDIAN_BIG);
            quint32 nMajor = read_uint32(note.nDataOffset + 4, result.endian == ENDIAN_BIG);
            quint32 nMinor = read_uint32(note.nDataOffset + 8, result.endian == ENDIAN_BIG);
            quint32 nSubMinor = read_uint32(note.nDataOffset + 12, result.endian == ENDIAN_BIG);

            if (result.osName == OSNAME_UNIX) {
                if (nOS == 0) result.osName = OSNAME_LINUX;
                //            else if (nOS==1)  result.osName=OSNAME_GNU;
                else if (nOS == 2) result.osName = OSNAME_SOLARIS;
                else if (nOS == 3) result.osName = OSNAME_FREEBSD;
                else if (nOS == 4) result.osName = OSNAME_NETBSD;
                else if (nOS == 5) result.osName = OSNAME_SYLLABLE;
            }

            QString sABI = QString("ABI: %1.%2.%3").arg(QString::number(nMajor), QString::number(nMinor), QString::number(nSubMinor));

            result.sOsVersion = appendText(result.sOsVersion, sABI, ", ");
        }

        if (result.osName == OSNAME_UNIX) {
            if (isSectionNamePresent(".note.android.ident", &listSectionRecords)) result.osName = OSNAME_ANDROID;
            else if (isSectionNamePresent(".note.minix.ident", &listSectionRecords)) result.osName = OSNAME_MINIX;
            else if (isSectionNamePresent(".note.netbsd.ident", &listSectionRecords)) result.osName = OSNAME_NETBSD;
            else if (isSectionNamePresent(".note.openbsd.ident", &listSectionRecords)) result.osName = OSNAME_OPENBSD;
        }

        if (result.osName == OSNAME_UNIX) {
            result.sOsVersion = QString("%1").arg(osabi);
        }

        result.sArch = getArch();
        result.mode = getMode();
        result.sType = typeIdToString(getType());
        result.endian = getEndian();

        if (result.nSize == 0) {
            result.bIsValid = false;
        }
    }

    return result;
}

QList<XELF_DEF::Elf_Phdr> XELF::_getPrograms(QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders, quint32 nType)
{
    QList<XELF_DEF::Elf_Phdr> listResult;

    qint32 nNumberOfPrograms = pListProgramHeaders->count();

    for (qint32 i = 0; i < nNumberOfPrograms; i++) {
        if (pListProgramHeaders->at(i).p_type == nType) {
            listResult.append(pListProgramHeaders->at(i));
        }
    }

    return listResult;
}

QList<XELF_DEF::Elf_Shdr> XELF::_getSections(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders, quint32 nType)
{
    QList<XELF_DEF::Elf_Shdr> listResult;

    qint32 nNumberOfSections = pListSectionHeaders->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        if (pListSectionHeaders->at(i).sh_type == nType) {
            listResult.append(pListSectionHeaders->at(i));
        }
    }

    return listResult;
}

QList<XELF::SECTION_RECORD> XELF::_getSectionRecords(QList<SECTION_RECORD> *pListSectionRecords, const QString &sName)
{
    QList<SECTION_RECORD> listResult;

    qint32 nNumberOfSections = pListSectionRecords->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        if (pListSectionRecords->at(i).sName == sName) {
            listResult.append(pListSectionRecords->at(i));
        }
    }

    return listResult;
}

QList<XBinary::DATASET> XELF::getDatasetsFromSections(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders)
{
    QList<XBinary::DATASET> listResult;

    quint32 nMainStringSection = getSectionStringTable();

    XBinary::OFFSETSIZE osStringTable = getSectionOffsetSize(nMainStringSection);

    qint32 nNumberOfSections = pListSectionHeaders->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        QString sSectionName = getStringFromIndex(osStringTable.nOffset, osStringTable.nSize, pListSectionHeaders->at(i).sh_name);

        if ((pListSectionHeaders->at(i).sh_type == 1) && (sSectionName == ".interp"))  // Interpreter TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_INTERPRETER;
            dataset.sName = QString("%1[%2]").arg("Interpreter").arg(sSectionName);  // TODO mb translate

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 2)  // Symbol table TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_SYMBOLTABLE;
            dataset.sName = QString("%1[%2]").arg("Symbol table").arg(sSectionName);  // TODO mb translate

            qint32 nSectionIndex = getSectionIndexByName(".strtab");

            if (nSectionIndex != -1) {
                XBinary::OFFSETSIZE osSymbolStringTable = getSectionOffsetSize(nSectionIndex);

                dataset.nStringTableOffset = osSymbolStringTable.nOffset;
                dataset.nStringTableSize = osSymbolStringTable.nSize;
            }

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 0xb)  // Symbol table dynamic TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_SYMBOLTABLE;
            dataset.sName = QString("%1[%2]").arg("Symbol table").arg(sSectionName);  // TODO mb translate

            qint32 nSectionIndex = getSectionIndexByName(".dynstr");

            if (nSectionIndex != -1) {
                XBinary::OFFSETSIZE osDynamicStringTable = getSectionOffsetSize(nSectionIndex);

                dataset.nStringTableOffset = osDynamicStringTable.nOffset;
                dataset.nStringTableSize = osDynamicStringTable.nSize;
            }

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 3)  // String table TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_STRINGTABLE;
            dataset.sName = QString("%1[%2]").arg("String table").arg(sSectionName);  // TODO mb translate

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 4)  // RELA TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_RELA;
            dataset.sName = QString("%1[%2]").arg("RELA").arg(sSectionName);  // TODO mb translate

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 6)  // Dynamic TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_DYNAMICTAGS;
            dataset.sName = QString("%1[%2]").arg("Dynamic tags").arg(sSectionName);  // TODO mb translate

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 7)  // Notes TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_NOTES;
            dataset.sName = QString("%1[%2]").arg("Notes").arg(sSectionName);  // TODO mb translate

            listResult.append(dataset);
        } else if (pListSectionHeaders->at(i).sh_type == 9)  // REL TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListSectionHeaders->at(i).sh_addr;
            dataset.nOffset = pListSectionHeaders->at(i).sh_offset;
            dataset.nSize = pListSectionHeaders->at(i).sh_size;
            dataset.nType = DS_REL;
            dataset.sName = QString("%1[%2]").arg("REL").arg(sSectionName);  // TODO mb translate

            listResult.append(dataset);
        }
    }

    return listResult;
}

QList<XBinary::DATASET> XELF::getDatasetsFromPrograms(QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders)
{
    QList<XBinary::DATASET> listResult;

    qint32 nNumberOfPrograms = pListProgramHeaders->count();

    for (qint32 i = 0; i < nNumberOfPrograms; i++) {
        if ((pListProgramHeaders->at(i).p_type == 3))  // Interpreter TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListProgramHeaders->at(i).p_vaddr;
            dataset.nOffset = pListProgramHeaders->at(i).p_offset;
            dataset.nSize = pListProgramHeaders->at(i).p_filesz;
            dataset.nType = DS_INTERPRETER;
            dataset.sName = QString("%1").arg("Interpreter");  // TODO mb translate

            listResult.append(dataset);
        } else if ((pListProgramHeaders->at(i).p_type == 4))  // Notes TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListProgramHeaders->at(i).p_vaddr;
            dataset.nOffset = pListProgramHeaders->at(i).p_offset;
            dataset.nSize = pListProgramHeaders->at(i).p_filesz;
            dataset.nType = DS_NOTES;
            dataset.sName = QString("%1").arg("Notes");  // TODO mb translate

            listResult.append(dataset);
        } else if ((pListProgramHeaders->at(i).p_type == 2))  // Tags TODO const
        {
            DATASET dataset = {};

            dataset.nAddress = pListProgramHeaders->at(i).p_vaddr;
            dataset.nOffset = pListProgramHeaders->at(i).p_offset;
            dataset.nSize = pListProgramHeaders->at(i).p_filesz;
            dataset.nType = DS_DYNAMICTAGS;
            dataset.sName = QString("%1").arg("Dynamic tags");  // TODO mb translate

            listResult.append(dataset);
        }
    }

    return listResult;
}

QList<XBinary::DATASET> XELF::getDatasetsFromTagStructs(XBinary::_MEMORY_MAP *pMemoryMap, QList<XELF::TAG_STRUCT> *pListTagStructs)
{
    QList<XBinary::DATASET> listResult;

    QList<TAG_STRUCT> listStrTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRTAB);
    QList<TAG_STRUCT> listStrSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRSZ);
    QList<TAG_STRUCT> listStrNeeded = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_NEEDED);
    QList<TAG_STRUCT> listRunPath = _getTagStructs(pListTagStructs, 0x1d);  // TODO const
    QList<TAG_STRUCT> listSymbols = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_SYMTAB);
    QList<TAG_STRUCT> listRelaTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELA);
    QList<TAG_STRUCT> listRelaSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELASZ);
    QList<TAG_STRUCT> listRelTab = _getTagStructs(pListTagStructs, 17);   // TODO const
    QList<TAG_STRUCT> listRelSize = _getTagStructs(pListTagStructs, 18);  // TODO const

    qint64 nStringTableOffset = 0;
    qint64 nStringTableSize = 0;

    if (listStrTab.count() && listStrSize.count()) {
        DATASET dataset = {};

        dataset.nAddress = listStrTab.at(0).nValue;
        dataset.nOffset = addressToOffset(pMemoryMap, dataset.nAddress);
        dataset.nSize = listStrSize.at(0).nValue;
        dataset.nType = DS_STRINGTABLE;
        dataset.sName = tr("String table");

        if (isOffsetAndSizeValid(pMemoryMap, dataset.nOffset, dataset.nSize)) {
            listResult.append(dataset);
        }

        nStringTableOffset = dataset.nOffset;
        nStringTableSize = dataset.nSize;
    }

    if (listRelaTab.count() && listRelaSize.count()) {
        DATASET dataset = {};

        dataset.nAddress = listRelaTab.at(0).nValue;
        dataset.nOffset = addressToOffset(pMemoryMap, dataset.nAddress);
        dataset.nSize = listRelaSize.at(0).nValue;
        dataset.nType = DS_RELA;
        dataset.sName = "RELA";
        dataset.nStringTableOffset = nStringTableOffset;
        dataset.nStringTableSize = nStringTableSize;

        listResult.append(dataset);
    }

    if (listRelTab.count() && listRelSize.count()) {
        DATASET dataset = {};

        dataset.nAddress = listRelTab.at(0).nValue;
        dataset.nOffset = addressToOffset(pMemoryMap, dataset.nAddress);
        dataset.nSize = listRelSize.at(0).nValue;
        dataset.nType = DS_REL;
        dataset.sName = "REL";
        dataset.nStringTableOffset = nStringTableOffset;
        dataset.nStringTableSize = nStringTableSize;

        listResult.append(dataset);
    }

    if (listStrNeeded.count()) {
        DATASET dataset = {};

        dataset.nAddress = 0;
        dataset.nOffset = 0;
        dataset.nSize = 0;
        dataset.nType = DS_LIBRARIES;
        dataset.sName = tr("Libraries");
        dataset.nStringTableOffset = nStringTableOffset;
        dataset.nStringTableSize = nStringTableSize;

        listResult.append(dataset);
    }

    if (listRunPath.count() && listStrTab.count() && listStrSize.count()) {
        XADDR nAddress = listStrTab.at(0).nValue;
        qint64 nOffset = addressToOffset(pMemoryMap, nAddress);
        qint64 nRunPath = listRunPath.at(0).nValue;
        qint64 nSize = listStrSize.at(0).nValue;

        if ((nRunPath >= 0) && (nRunPath < nSize)) {
            DATASET dataset = {};

            dataset.nAddress = nAddress + nRunPath;
            dataset.nOffset = nOffset + nRunPath;
            QString sAnsiString = read_ansiString(dataset.nOffset);
            dataset.nSize = sAnsiString.length();
            dataset.nType = DS_RUNPATH;
            dataset.sName = tr("Run path");
            dataset.nStringTableOffset = nStringTableOffset;
            dataset.nStringTableSize = nStringTableSize;

            listResult.append(dataset);
        }
    }

    if (listSymbols.count()) {
        DATASET dataset = {};

        dataset.nAddress = listSymbols.at(0).nValue;
        dataset.nOffset = addressToOffset(pMemoryMap, dataset.nAddress);
        dataset.nSize = getSymTableSize(dataset.nOffset);
        dataset.nType = DS_SYMBOLTABLE;
        dataset.sName = tr("Symbol table");
        dataset.nStringTableOffset = nStringTableOffset;
        dataset.nStringTableSize = nStringTableSize;

        listResult.append(dataset);
    }

    return listResult;
}

QList<XELF_DEF::Elf32_Sym> XELF::getElf32_SymList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf32_Sym> listResult;

    bool bIsBigEndian = isBigEndian();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while (nSize >= (qint64)sizeof(XELF_DEF::Elf32_Sym)) {
        XELF_DEF::Elf32_Sym record = _readElf32_Sym(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += sizeof(XELF_DEF::Elf32_Sym);
        nSize -= sizeof(XELF_DEF::Elf32_Sym);
    }

    return listResult;
}

QList<XELF_DEF::Elf64_Sym> XELF::getElf64_SymList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf64_Sym> listResult;

    bool bIsBigEndian = isBigEndian();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while (nSize >= (qint64)sizeof(XELF_DEF::Elf64_Sym)) {
        XELF_DEF::Elf64_Sym record = _readElf64_Sym(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += sizeof(XELF_DEF::Elf64_Sym);
        nSize -= sizeof(XELF_DEF::Elf64_Sym);
    }

    return listResult;
}

QList<XELF_DEF::Elf_Sym> XELF::getElf_SymList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf_Sym> listResult;

    bool bIsBigEndian = isBigEndian();
    bool bIs64 = is64();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    qint64 nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);

    while (nSize >= nEntrySize) {
        XELF_DEF::Elf_Sym record = {};

        if (bIs64) {
            XELF_DEF::Elf64_Sym _record = _readElf64_Sym(nOffset, bIsBigEndian);

            record.st_name = _record.st_name;
            record.st_info = _record.st_info;
            record.st_other = _record.st_other;
            record.st_shndx = _record.st_shndx;
            record.st_value = _record.st_value;
            record.st_size = _record.st_size;

            nOffset += sizeof(XELF_DEF::Elf64_Sym);
            nSize -= sizeof(XELF_DEF::Elf64_Sym);
        } else {
            XELF_DEF::Elf32_Sym _record = _readElf32_Sym(nOffset, bIsBigEndian);

            record.st_name = _record.st_name;
            record.st_info = _record.st_info;
            record.st_other = _record.st_other;
            record.st_shndx = _record.st_shndx;
            record.st_value = _record.st_value;
            record.st_size = _record.st_size;

            nOffset += sizeof(XELF_DEF::Elf32_Sym);
            nSize -= sizeof(XELF_DEF::Elf32_Sym);
        }

        listResult.append(record);
    }

    return listResult;
}

XELF_DEF::Elf32_Sym XELF::_readElf32_Sym(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf32_Sym result = {};

    result.st_name = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_name), bIsBigEndian);
    result.st_value = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_value), bIsBigEndian);
    result.st_size = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_size), bIsBigEndian);
    result.st_info = read_uint8(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_info));
    result.st_other = read_uint8(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_other));
    result.st_shndx = read_uint16(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_shndx), bIsBigEndian);

    return result;
}

XELF_DEF::Elf64_Sym XELF::_readElf64_Sym(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf64_Sym result = {};

    result.st_name = read_uint32(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_name), bIsBigEndian);
    result.st_info = read_uint8(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_info));
    result.st_other = read_uint8(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_other));
    result.st_shndx = read_uint16(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_shndx), bIsBigEndian);
    result.st_value = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_value), bIsBigEndian);
    result.st_size = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_size), bIsBigEndian);

    return result;
}

void XELF::_setElf32_Sym_st_name(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_name), nValue, isBigEndian());
}

void XELF::_setElf32_Sym_st_value(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_value), nValue, isBigEndian());
}

void XELF::_setElf32_Sym_st_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_size), nValue, isBigEndian());
}

void XELF::_setElf32_Sym_st_info(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_info), nValue);
}

void XELF::_setElf32_Sym_st_other(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_other), nValue);
}

void XELF::_setElf32_Sym_st_shndx(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XELF_DEF::Elf32_Sym, st_shndx), nValue, isBigEndian());
}

void XELF::_setElf64_Sym_st_name(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_name), nValue, isBigEndian());
}

void XELF::_setElf64_Sym_st_info(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_info), nValue);
}

void XELF::_setElf64_Sym_st_other(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_other), nValue);
}

void XELF::_setElf64_Sym_st_shndx(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_shndx), nValue, isBigEndian());
}

void XELF::_setElf64_Sym_st_value(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_value), nValue, isBigEndian());
}

void XELF::_setElf64_Sym_st_size(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Sym, st_size), nValue, isBigEndian());
}

qint64 XELF::getSymSize()
{
    quint64 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = sizeof(XELF_DEF::Elf64_Sym);
    } else {
        nResult = sizeof(XELF_DEF::Elf32_Sym);
    }

    return nResult;
}

qint64 XELF::getSymTableSize(qint64 nOffset)
{
    qint64 nResult = 0;

    bool bIsBigEndian = isBigEndian();
    bool bIs64 = is64();

    // The first (null) entry is always counted; the scan stops at the end of the device
    qint64 nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);
    qint64 nTotalSize = getSize();

    nResult += nEntrySize;
    nOffset += nEntrySize;

    while ((nOffset >= 0) && (nOffset + nEntrySize <= nTotalSize)) {
        quint8 nInfo = 0;
        quint8 nOther = 0;

        if (bIs64) {
            XELF_DEF::Elf64_Sym record = _readElf64_Sym(nOffset, bIsBigEndian);
            nInfo = record.st_info;
            nOther = record.st_other;
        } else {
            XELF_DEF::Elf32_Sym record = _readElf32_Sym(nOffset, bIsBigEndian);
            nInfo = record.st_info;
            nOther = record.st_other;
        }

        if ((!nInfo) || (nOther)) {
            break;
        }

        nResult += nEntrySize;
        nOffset += nEntrySize;
    }

    return nResult;
}

qint32 XELF::getNumberOfSymbols(qint64 nOffset, PDSTRUCT *pPdStruct)
{
    bool bIsBigEndian = isBigEndian();
    bool bIs64 = is64();

    return getNumberOfSymbols(nOffset, bIsBigEndian, bIs64, pPdStruct);
}

qint32 XELF::getNumberOfSymbols(qint64 nOffset, bool bIsBigEndian, bool bIs64, PDSTRUCT *pPdStruct)
{
    qint32 nResult = 0;

    // The first (null) entry counts as one symbol; the scan stops at the end of the device
    qint64 nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);
    qint64 nTotalSize = getSize();

    nResult++;
    nOffset += nEntrySize;

    while (XBinary::isPdStructNotCanceled(pPdStruct) && (nOffset >= 0) && (nOffset + nEntrySize <= nTotalSize) && (nResult < 0x7FFFFFFF)) {
        quint8 nInfo = 0;
        quint8 nOther = 0;

        if (bIs64) {
            XELF_DEF::Elf64_Sym record = _readElf64_Sym(nOffset, bIsBigEndian);
            nInfo = record.st_info;
            nOther = record.st_other;
        } else {
            XELF_DEF::Elf32_Sym record = _readElf32_Sym(nOffset, bIsBigEndian);
            nInfo = record.st_info;
            nOther = record.st_other;
        }

        if ((!nInfo) || (nOther)) {
            break;
        }

        nResult++;
        nOffset += nEntrySize;
    }

    return nResult;
}

XELF_DEF::Elf32_Rel XELF::_readElf32_Rel(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf32_Rel result = {};

    result.r_offset = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rel, r_offset), bIsBigEndian);
    result.r_info = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rel, r_info), bIsBigEndian);

    return result;
}

XELF_DEF::Elf64_Rel XELF::_readElf64_Rel(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf64_Rel result = {};

    result.r_offset = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rel, r_offset), bIsBigEndian);
    result.r_info = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rel, r_info), bIsBigEndian);

    return result;
}

XELF_DEF::Elf32_Rela XELF::_readElf32_Rela(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf32_Rela result = {};

    result.r_offset = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rela, r_offset), bIsBigEndian);
    result.r_info = read_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rela, r_info), bIsBigEndian);
    result.r_addend = read_int32(nOffset + offsetof(XELF_DEF::Elf32_Rela, r_addend), bIsBigEndian);

    return result;
}

XELF_DEF::Elf64_Rela XELF::_readElf64_Rela(qint64 nOffset, bool bIsBigEndian)
{
    XELF_DEF::Elf64_Rela result = {};

    result.r_offset = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rela, r_offset), bIsBigEndian);
    result.r_info = read_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rela, r_info), bIsBigEndian);
    result.r_addend = read_int64(nOffset + offsetof(XELF_DEF::Elf64_Rela, r_addend), bIsBigEndian);

    return result;
}

QList<XELF_DEF::Elf32_Rel> XELF::getElf32_RelList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf32_Rel> listResult;

    bool bIsBigEndian = isBigEndian();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while (nSize >= (qint64)sizeof(XELF_DEF::Elf32_Rel)) {
        XELF_DEF::Elf32_Rel record = _readElf32_Rel(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += sizeof(XELF_DEF::Elf32_Rel);
        nSize -= sizeof(XELF_DEF::Elf32_Rel);
    }

    return listResult;
}

QList<XELF_DEF::Elf64_Rel> XELF::getElf64_RelList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf64_Rel> listResult;

    bool bIsBigEndian = isBigEndian();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while (nSize >= (qint64)sizeof(XELF_DEF::Elf64_Rel)) {
        XELF_DEF::Elf64_Rel record = _readElf64_Rel(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += sizeof(XELF_DEF::Elf64_Rel);
        nSize -= sizeof(XELF_DEF::Elf64_Rel);
    }

    return listResult;
}

QList<XELF_DEF::Elf32_Rela> XELF::getElf32_RelaList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf32_Rela> listResult;

    bool bIsBigEndian = isBigEndian();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while (nSize >= (qint64)sizeof(XELF_DEF::Elf32_Rela)) {
        XELF_DEF::Elf32_Rela record = _readElf32_Rela(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += sizeof(XELF_DEF::Elf32_Rela);
        nSize -= sizeof(XELF_DEF::Elf32_Rela);
    }

    return listResult;
}

QList<XELF_DEF::Elf64_Rela> XELF::getElf64_RelaList(qint64 nOffset, qint64 nSize)
{
    QList<XELF_DEF::Elf64_Rela> listResult;

    bool bIsBigEndian = isBigEndian();

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while (nSize >= (qint64)sizeof(XELF_DEF::Elf64_Rela)) {
        XELF_DEF::Elf64_Rela record = _readElf64_Rela(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += sizeof(XELF_DEF::Elf64_Rela);
        nSize -= sizeof(XELF_DEF::Elf64_Rela);
    }

    return listResult;
}

void XELF::_setElf32_Rel_r_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rel, r_offset), nValue, isBigEndian());
}

void XELF::_setElf32_Rel_r_info(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rel, r_info), nValue, isBigEndian());
}

void XELF::_setElf64_Rel_r_offset(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rel, r_offset), nValue, isBigEndian());
}

void XELF::_setElf64_Rel_r_info(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rel, r_info), nValue, isBigEndian());
}

void XELF::_setElf32_Rela_r_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rela, r_offset), nValue, isBigEndian());
}

void XELF::_setElf32_Rela_r_info(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rela, r_info), nValue, isBigEndian());
}

void XELF::_setElf32_Rela_r_addend(qint64 nOffset, qint32 nValue)
{
    write_uint32(nOffset + offsetof(XELF_DEF::Elf32_Rela, r_addend), (quint32)nValue, isBigEndian());
}

void XELF::_setElf64_Rela_r_offset(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rela, r_offset), nValue, isBigEndian());
}

void XELF::_setElf64_Rela_r_info(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rela, r_info), nValue, isBigEndian());
}

void XELF::_setElf64_Rela_r_addend(qint64 nOffset, qint64 nValue)
{
    write_uint64(nOffset + offsetof(XELF_DEF::Elf64_Rela, r_addend), (quint64)nValue, isBigEndian());
}

quint32 XELF::getNumberOfSections()
{
    quint32 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = getHdr64_shnum();
    } else {
        nResult = getHdr32_shnum();
    }

    if (nResult == 0) {
        quint64 nOffset = 0;

        if (bIs64) {
            nOffset = getHdr64_shoff();
        } else {
            nOffset = getHdr32_shoff();
        }

        if (nOffset) {
            bool bIsBigEndian = isBigEndian();

            if (bIs64) {
                XELF_DEF::Elf64_Shdr record = _readElf64_Shdr(nOffset, bIsBigEndian);
                nResult = record.sh_size;
            } else {
                XELF_DEF::Elf32_Shdr record = _readElf32_Shdr(nOffset, bIsBigEndian);
                nResult = record.sh_size;
            }
        }
    }

    return nResult;
}

quint16 XELF::getNumberOfPrograms()
{
    quint16 nResult = 0;

    if (is64()) {
        nResult = getHdr64_phnum();
    } else {
        nResult = getHdr32_phnum();
    }

    return nResult;
}

bool XELF::isSectionsTablePresent()
{
    return (bool)getNumberOfSections();
}

bool XELF::isProgramsTablePresent()
{
    return (bool)getNumberOfPrograms();
}

QString XELF::getFileFormatExt()
{
    QString sResult;

    TYPE _type = (TYPE)getType();

    if (_type == TYPE_DYN) {
        sResult = "so";
    } else {
        sResult = "elf";
    }

    return sResult;
}

QString XELF::getFileFormatExtsString()
{
    return QString("ELF(elf, so)");
}

qint64 XELF::getFileFormatSize(PDSTRUCT *pPdStruct)
{
    qint64 nResult = 0;

    {
        _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_SEGMENTS, pPdStruct);

        nResult = _calculateRawSize(&memoryMap, pPdStruct);
    }

    if (nResult == 0) {
        _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_SECTIONS, pPdStruct);

        nResult = _calculateRawSize(&memoryMap, pPdStruct);
    }

    return nResult;
}

QString XELF::getMIMEString()
{
    return "application/x-elf";
}

bool XELF::fixDump(const QString &sResultFile, const FIXDUMP_OPTIONS &fixDumpOptions, PDSTRUCT *pPdStruct)
{
    bool bResult = false;

    QFile file;
    file.setFileName(sResultFile);

    if (fixDumpOptions.bOptimizeSize) {
        if (file.open(QIODevice::ReadWrite)) {
            QByteArray baHeaders = getHeaders();

            bool bWriteOk = (file.write(baHeaders) == baHeaders.size());

            // TODO

            file.close();

            bResult = bWriteOk && (file.error() == QFile::NoError);
        }
    } else {
        QString sSrcFile = getDeviceFileName(getDevice());
        bResult = XBinary::copyFile(sSrcFile, sResultFile);
    }

    if (bResult && fixDumpOptions.bSetEntryPoint) {
        bResult = false;

        if (file.open(QIODevice::ReadWrite)) {
            XELF elf(&file);

            if (elf.isValid(pPdStruct)) {
                if ((fixDumpOptions.bFixSegments) && (!(fixDumpOptions.bOptimizeSize))) {
                    if (elf.is64()) {
                        qint32 nNumberOfSegments = getHdr64_phnum();
                        for (qint32 i = 0; i < nNumberOfSegments; i++) {
                            // TODO
                        }
                    } else {
                        qint32 nNumberOfSegments = getHdr32_phnum();
                        for (qint32 i = 0; i < nNumberOfSegments; i++) {
                            // TODO
                        }
                    }
                }

                if (fixDumpOptions.bSetEntryPoint) {
                    if (elf.is64()) {
                        elf.setHdr64_entry((quint64)fixDumpOptions.nEntryPoint);
                    } else {
                        elf.setHdr32_entry((quint32)fixDumpOptions.nEntryPoint);
                    }
                }

                bResult = true;
            }

            file.close();

            bResult = bResult && (file.error() == QFile::NoError);
        }
    }

    return bResult;
}

XELF::FIXDUMP_OPTIONS XELF::getFixDumpOptions(PDSTRUCT *pPdStruct)
{
    XELF::FIXDUMP_OPTIONS result = {};

    _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);

    result.bOptimizeSize = true;
    result.bFixSegments = true;
    result.bSetEntryPoint = false;
    result.nEntryPoint = getEntryPointAddress(&memoryMap);

    return result;
}

QByteArray XELF::getHeaders()
{
    qint64 nSize = 0;

    if (is64()) {
        nSize = getHdr64_phoff() + getHdr64_phentsize() * getHdr64_phnum();
    } else {
        nSize = getHdr32_phoff() + getHdr32_phentsize() * getHdr32_phnum();
    }

    return read_array(0, nSize);
}

QMap<quint64, QString> XELF::getRelTypes_x86()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_RelTypes_x86, sizeof(_TABLE_XELF_RelTypes_x86) / sizeof(XBinary::XIDSTRING), PREFIX_R);
}

QMap<quint64, QString> XELF::getRelTypesS_x86()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_RelTypes_x86, sizeof(_TABLE_XELF_RelTypes_x86) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getRelTypes_x64()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_RelTypes_x64, sizeof(_TABLE_XELF_RelTypes_x64) / sizeof(XBinary::XIDSTRING), PREFIX_R);
}

QMap<quint64, QString> XELF::getRelTypesS_x64()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_RelTypes_x64, sizeof(_TABLE_XELF_RelTypes_x64) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getRelTypes_SPARC()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_RelTypes_SPARC, sizeof(_TABLE_XELF_RelTypes_SPARC) / sizeof(XBinary::XIDSTRING), PREFIX_R);
}

QMap<quint64, QString> XELF::getRelTypesS_SPARC()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_RelTypes_SPARC, sizeof(_TABLE_XELF_RelTypes_SPARC) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getStBinds()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_StBinds, sizeof(_TABLE_XELF_StBinds) / sizeof(XBinary::XIDSTRING), PREFIX_STB);
}

QMap<quint64, QString> XELF::getStBindsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_StBinds, sizeof(_TABLE_XELF_StBinds) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getStTypes()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XELF_StTypes, sizeof(_TABLE_XELF_StTypes) / sizeof(XBinary::XIDSTRING), PREFIX_STT);
}

QMap<quint64, QString> XELF::getStTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_StTypes, sizeof(_TABLE_XELF_StTypes) / sizeof(XBinary::XIDSTRING));
}

QList<QString> XELF::getSearchSignatures()
{
    QList<QString> listResult;

    listResult.append("7F'ELF'");

    return listResult;
}

XBinary *XELF::createInstance(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress)
{
    Q_UNUSED(bIsImage)
    Q_UNUSED(nModuleAddress)

    return new XELF(pDevice);
}

XBinary::XCONVERT _TABLE_XELF_STRUCTID[] = {
    {XELF::STRUCTID_UNKNOWN, "Unknown", QObject::tr("Unknown")},      {XELF::STRUCTID_ELF_EHDR32, "ELF_EHDR32", QString("ELF_EHDR32")},
    {XELF::STRUCTID_ELF_EHDR64, "ELF_EHDR64", QString("ELF_EHDR64")}, {XELF::STRUCTID_ELF_PHDR32, "ELF_PHDR32", QString("ELF_PHDR32")},
    {XELF::STRUCTID_ELF_PHDR64, "ELF_PHDR64", QString("ELF_PHDR64")}, {XELF::STRUCTID_ELF_SHDR32, "ELF_SHDR32", QString("ELF_SHDR32")},
    {XELF::STRUCTID_ELF_SHDR64, "ELF_SHDR64", QString("ELF_SHDR64")}, {XELF::STRUCTID_ELF_DYN32, "ELF_DYN32", QString("ELF_DYN32")},
    {XELF::STRUCTID_ELF_DYN64, "ELF_DYN64", QString("ELF_DYN64")},    {XELF::STRUCTID_ELF_SYM32, "ELF_SYM32", QString("ELF_SYM32")},
    {XELF::STRUCTID_ELF_SYM64, "ELF_SYM64", QString("ELF_SYM64")},    {XELF::STRUCTID_ELF_REL32, "ELF_REL32", QString("ELF_REL32")},
    {XELF::STRUCTID_ELF_REL64, "ELF_REL64", QString("ELF_REL64")},    {XELF::STRUCTID_ELF_RELA32, "ELF_RELA32", QString("ELF_RELA32")},
    {XELF::STRUCTID_ELF_RELA64, "ELF_RELA64", QString("ELF_RELA64")}, {XELF::STRUCTID_ELF_NOTE, "ELF_NOTE", QString("ELF_NOTE")},
    {XELF::STRUCTID_ELF_INTERP, "ELF_INTERP", QString("ELF_INTERP")},
};

QString XELF::structIDToString(quint32 nID)
{
    return XBinary::XCONVERT_idToTransString(nID, _TABLE_XELF_STRUCTID, sizeof(_TABLE_XELF_STRUCTID) / sizeof(XBinary::XCONVERT));
}

quint32 XELF::ftStringToStructID(const QString &sFtString)
{
    return XCONVERT_ftStringToId(sFtString, _TABLE_XELF_STRUCTID, sizeof(_TABLE_XELF_STRUCTID) / sizeof(XBinary::XCONVERT));
}

QList<XBinary::XFRECORD> XELF::getXFRecords(FT fileType, quint32 nStructID, const XLOC &xLoc)
{
    Q_UNUSED(fileType)
    Q_UNUSED(xLoc)

    QList<XBinary::XFRECORD> listResult;

    if (nStructID == STRUCTID_ELF_EHDR32) {
        listResult.append({"e_ident", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_ident), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"e_type", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_type), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"e_machine", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_machine), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"e_version", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_version), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"e_entry", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_entry), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
        listResult.append({"e_phoff", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_phoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"e_shoff", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_shoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"e_flags", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"e_ehsize", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_ehsize), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"e_phentsize", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_phentsize), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"e_phnum", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_phnum), 2, XFRECORD_FLAG_COUNT, VT_UINT16});
        listResult.append({"e_shentsize", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_shentsize), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"e_shnum", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_shnum), 2, XFRECORD_FLAG_COUNT, VT_UINT16});
        listResult.append({"e_shstrndx", (qint32)offsetof(XELF_DEF::Elf32_Ehdr, e_shstrndx), 2, XFRECORD_FLAG_NONE, VT_UINT16});
    } else if (nStructID == STRUCTID_ELF_EHDR64) {
        listResult.append({"e_ident", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_ident), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"e_type", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_type), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"e_machine", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_machine), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"e_version", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_version), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"e_entry", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_entry), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
        listResult.append({"e_phoff", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_phoff), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"e_shoff", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_shoff), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"e_flags", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"e_ehsize", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_ehsize), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"e_phentsize", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_phentsize), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"e_phnum", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_phnum), 2, XFRECORD_FLAG_COUNT, VT_UINT16});
        listResult.append({"e_shentsize", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_shentsize), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"e_shnum", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_shnum), 2, XFRECORD_FLAG_COUNT, VT_UINT16});
        listResult.append({"e_shstrndx", (qint32)offsetof(XELF_DEF::Elf64_Ehdr, e_shstrndx), 2, XFRECORD_FLAG_NONE, VT_UINT16});
    } else if (nStructID == STRUCTID_ELF_PHDR32) {
        listResult.append({"p_type", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_type), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"p_offset", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"p_vaddr", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_vaddr), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
        listResult.append({"p_paddr", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_paddr), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
        listResult.append({"p_filesz", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_filesz), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"p_memsz", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_memsz), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"p_flags", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"p_align", (qint32)offsetof(XELF_DEF::Elf32_Phdr, p_align), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
    } else if (nStructID == STRUCTID_ELF_PHDR64) {
        listResult.append({"p_type", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_type), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"p_flags", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"p_offset", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_offset), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"p_vaddr", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_vaddr), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
        listResult.append({"p_paddr", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_paddr), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
        listResult.append({"p_filesz", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_filesz), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"p_memsz", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_memsz), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"p_align", (qint32)offsetof(XELF_DEF::Elf64_Phdr, p_align), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
    } else if (nStructID == STRUCTID_ELF_SHDR32) {
        listResult.append({"sh_name", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_name), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_type", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_type), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_flags", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_addr", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_addr), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
        listResult.append({"sh_offset", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"sh_size", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"sh_link", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_link), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_info", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_info), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_addralign", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_addralign), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"sh_entsize", (qint32)offsetof(XELF_DEF::Elf32_Shdr, sh_entsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
    } else if (nStructID == STRUCTID_ELF_SHDR64) {
        listResult.append({"sh_name", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_name), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_type", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_type), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_flags", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_flags), 8, XFRECORD_FLAG_NONE, VT_UINT64});
        listResult.append({"sh_addr", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_addr), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
        listResult.append({"sh_offset", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_offset), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"sh_size", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_size), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"sh_link", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_link), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_info", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_info), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sh_addralign", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_addralign), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"sh_entsize", (qint32)offsetof(XELF_DEF::Elf64_Shdr, sh_entsize), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
    } else if (nStructID == STRUCTID_ELF_DYN32) {
        listResult.append({"d_tag", (qint32)offsetof(XELF_DEF::Elf32_Dyn, d_tag), 4, XFRECORD_FLAG_NONE, VT_INT32});
        listResult.append({"d_un", (qint32)offsetof(XELF_DEF::Elf32_Dyn, d_un), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_ELF_DYN64) {
        listResult.append({"d_tag", (qint32)offsetof(XELF_DEF::Elf64_Dyn, d_tag), 8, XFRECORD_FLAG_NONE, VT_INT64});
        listResult.append({"d_un", (qint32)offsetof(XELF_DEF::Elf64_Dyn, d_un), 8, XFRECORD_FLAG_NONE, VT_UINT64});
    } else if (nStructID == STRUCTID_ELF_SYM32) {
        listResult.append({"st_name", (qint32)offsetof(XELF_DEF::Elf32_Sym, st_name), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"st_value", (qint32)offsetof(XELF_DEF::Elf32_Sym, st_value), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
        listResult.append({"st_size", (qint32)offsetof(XELF_DEF::Elf32_Sym, st_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"st_info", (qint32)offsetof(XELF_DEF::Elf32_Sym, st_info), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"st_other", (qint32)offsetof(XELF_DEF::Elf32_Sym, st_other), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"st_shndx", (qint32)offsetof(XELF_DEF::Elf32_Sym, st_shndx), 2, XFRECORD_FLAG_NONE, VT_UINT16});
    } else if (nStructID == STRUCTID_ELF_SYM64) {
        listResult.append({"st_name", (qint32)offsetof(XELF_DEF::Elf64_Sym, st_name), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"st_info", (qint32)offsetof(XELF_DEF::Elf64_Sym, st_info), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"st_other", (qint32)offsetof(XELF_DEF::Elf64_Sym, st_other), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"st_shndx", (qint32)offsetof(XELF_DEF::Elf64_Sym, st_shndx), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"st_value", (qint32)offsetof(XELF_DEF::Elf64_Sym, st_value), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
        listResult.append({"st_size", (qint32)offsetof(XELF_DEF::Elf64_Sym, st_size), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
    } else if (nStructID == STRUCTID_ELF_REL32) {
        listResult.append({"r_offset", (qint32)offsetof(XELF_DEF::Elf32_Rel, r_offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"r_info", (qint32)offsetof(XELF_DEF::Elf32_Rel, r_info), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_ELF_REL64) {
        listResult.append({"r_offset", (qint32)offsetof(XELF_DEF::Elf64_Rel, r_offset), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"r_info", (qint32)offsetof(XELF_DEF::Elf64_Rel, r_info), 8, XFRECORD_FLAG_NONE, VT_UINT64});
    } else if (nStructID == STRUCTID_ELF_RELA32) {
        listResult.append({"r_offset", (qint32)offsetof(XELF_DEF::Elf32_Rela, r_offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"r_info", (qint32)offsetof(XELF_DEF::Elf32_Rela, r_info), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"r_addend", (qint32)offsetof(XELF_DEF::Elf32_Rela, r_addend), 4, XFRECORD_FLAG_NONE, VT_INT32});
    } else if (nStructID == STRUCTID_ELF_RELA64) {
        listResult.append({"r_offset", (qint32)offsetof(XELF_DEF::Elf64_Rela, r_offset), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"r_info", (qint32)offsetof(XELF_DEF::Elf64_Rela, r_info), 8, XFRECORD_FLAG_NONE, VT_UINT64});
        listResult.append({"r_addend", (qint32)offsetof(XELF_DEF::Elf64_Rela, r_addend), 8, XFRECORD_FLAG_NONE, VT_INT64});
    } else if (nStructID == STRUCTID_ELF_NOTE) {
        // Nhdr is the same layout for 32/64-bit ELF (three 32-bit words followed by name+desc)
        listResult.append({"n_namesz", 0, 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"n_descsz", 4, 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"n_type", 8, 4, XFRECORD_FLAG_NONE, VT_UINT32});
        // Variable-length fields: name is null-terminated, name and descriptor padded to 4 bytes
        bool bIsBigEndian = isBigEndian();
        quint32 nNameLength = read_uint32(xLoc.nLocation + 0, bIsBigEndian);
        quint32 nDescLength = read_uint32(xLoc.nLocation + 4, bIsBigEndian);

        if ((nNameLength > 0) && (nNameLength <= 0x1000)) {
            listResult.append({"name", 12, (qint32)nNameLength, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        }

        if ((nDescLength > 0) && (nDescLength <= 0x10000)) {
            listResult.append({"desc", 12 + (qint32)S_ALIGN_UP(nNameLength, 4), (qint32)nDescLength, XFRECORD_FLAG_NONE, VT_BYTE_ARRAY});
        }
    } else if (nStructID == STRUCTID_ELF_INTERP) {
        // PT_INTERP segment holds a null-terminated interpreter path
        QString sInterp = read_ansiString(xLoc.nLocation);
        listResult.append({"interpreter", 0, (qint32)(sInterp.size() + 1), XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
    }

    return listResult;
}

static qint32 _getELFXFRecordsSize(const QList<XBinary::XFRECORD> &listRecords)
{
    qint32 nResult = 0;

    for (const XBinary::XFRECORD &record : listRecords) {
        nResult = qMax(nResult, record.nOffset + record.nSize);
    }

    return nResult;
}

static XBinary::XIDSTRING *_getELFRelTypesTable(const QString &sArch, qint32 *pnCount)
{
    XBinary::XIDSTRING *pResult = nullptr;
    qint32 nCount = 0;

    if (sArch == "386") {
        pResult = _TABLE_XELF_RelTypes_x86;
        nCount = sizeof(_TABLE_XELF_RelTypes_x86) / sizeof(XBinary::XIDSTRING);
    } else if (sArch == "AMD64") {
        pResult = _TABLE_XELF_RelTypes_x64;
        nCount = sizeof(_TABLE_XELF_RelTypes_x64) / sizeof(XBinary::XIDSTRING);
    } else if ((sArch == "SPARC") || (sArch == "SPARCV9") || (sArch == "SPARC32PLUS")) {
        pResult = _TABLE_XELF_RelTypes_SPARC;
        nCount = sizeof(_TABLE_XELF_RelTypes_SPARC) / sizeof(XBinary::XIDSTRING);
    } else if ((sArch == "MIPS") || (sArch == "MIPS_RS3_LE") || (sArch == "MIPS_X")) {
        pResult = _TABLE_XELF_RelTypes_MIPS;
        nCount = sizeof(_TABLE_XELF_RelTypes_MIPS) / sizeof(XBinary::XIDSTRING);
    }

    if (pnCount) {
        *pnCount = nCount;
    }

    return pResult;
}

static void _appendELFXFDataSt(XBinary::XFHEADER *pHeader, quint32 nId, bool bIs64, const QString &sArch)
{
    if (!pHeader) {
        return;
    }

    if ((nId == XELF::STRUCTID_ELF_EHDR32) || (nId == XELF::STRUCTID_ELF_EHDR64)) {
        pHeader->listDataSt.append({1, 0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_Types, sizeof(_TABLE_XELF_Types) / sizeof(XBinary::XIDSTRING)});
        pHeader->listDataSt.append({2, 0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_Machines, sizeof(_TABLE_XELF_Machines) / sizeof(XBinary::XIDSTRING)});
    } else if ((nId == XELF::STRUCTID_ELF_PHDR32) || (nId == XELF::STRUCTID_ELF_PHDR64)) {
        pHeader->listDataSt.append({0, 0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_ProgramTypes_Base, sizeof(_TABLE_XELF_ProgramTypes_Base) / sizeof(XBinary::XIDSTRING)});
        pHeader->listDataSt.append(
            {bIs64 ? 1 : 6, 0xFFFFFFFF, XBinary::XFDATASTYPE_FLAGS, _TABLE_XELF_ProgramFlags, sizeof(_TABLE_XELF_ProgramFlags) / sizeof(XBinary::XIDSTRING)});
    } else if ((nId == XELF::STRUCTID_ELF_SHDR32) || (nId == XELF::STRUCTID_ELF_SHDR64)) {
        pHeader->listDataSt.append({1, 0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_SectionTypes, sizeof(_TABLE_XELF_SectionTypes) / sizeof(XBinary::XIDSTRING)});
        pHeader->listDataSt.append(
            {2, 0xFFFFFFFFFFFFFFFF, XBinary::XFDATASTYPE_FLAGS, _TABLE_XELF_SectionFlags, sizeof(_TABLE_XELF_SectionFlags) / sizeof(XBinary::XIDSTRING)});
    } else if ((nId == XELF::STRUCTID_ELF_DYN32) || (nId == XELF::STRUCTID_ELF_DYN64)) {
        pHeader->listDataSt.append({0, 0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_DynamicTags_Base, sizeof(_TABLE_XELF_DynamicTags_Base) / sizeof(XBinary::XIDSTRING)});
    } else if (nId == XELF::STRUCTID_ELF_SYM32) {
        pHeader->listDataSt.append({3, 0x0F, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_StTypes, sizeof(_TABLE_XELF_StTypes) / sizeof(XBinary::XIDSTRING), "st_type"});
        pHeader->listDataSt.append({3, 0xF0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_StBinds, sizeof(_TABLE_XELF_StBinds) / sizeof(XBinary::XIDSTRING), "st_bind"});
        pHeader->listDataSt.append(
            {4, 0x03, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_StVisibilities, sizeof(_TABLE_XELF_StVisibilities) / sizeof(XBinary::XIDSTRING), "st_visibility"});
    } else if (nId == XELF::STRUCTID_ELF_SYM64) {
        pHeader->listDataSt.append({1, 0x0F, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_StTypes, sizeof(_TABLE_XELF_StTypes) / sizeof(XBinary::XIDSTRING), "st_type"});
        pHeader->listDataSt.append({1, 0xF0, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_StBinds, sizeof(_TABLE_XELF_StBinds) / sizeof(XBinary::XIDSTRING), "st_bind"});
        pHeader->listDataSt.append(
            {2, 0x03, XBinary::XFDATASTYPE_LIST, _TABLE_XELF_StVisibilities, sizeof(_TABLE_XELF_StVisibilities) / sizeof(XBinary::XIDSTRING), "st_visibility"});
    } else if ((nId == XELF::STRUCTID_ELF_REL32) || (nId == XELF::STRUCTID_ELF_REL64) || (nId == XELF::STRUCTID_ELF_RELA32) || (nId == XELF::STRUCTID_ELF_RELA64)) {
        qint32 nRelTypesCount = 0;
        XBinary::XIDSTRING *pRelTypes = _getELFRelTypesTable(sArch, &nRelTypesCount);

        if (pRelTypes) {
            pHeader->listDataSt.append({1, bIs64 ? 0xFFFFFFFF : 0xFF, XBinary::XFDATASTYPE_LIST, pRelTypes, nRelTypesCount, "r_type"});
        }
    }
}

static XBinary::XFHEADER _createELFXFTable(XELF *pELF, const XBinary::XFSTRUCT &xfStruct, quint32 nId, qint64 nRowSize, bool bIs64)
{
    XBinary::XFHEADER xfTable = {};
    xfTable.sParentTag = xfStruct.sParent;
    xfTable.fileType = xfStruct.fileType;
    xfTable.structID = static_cast<XBinary::STRUCTID>(nId);
    xfTable.xLoc = xfStruct.xLoc;
    xfTable.xfType = XBinary::XFTYPE_TABLE;
    xfTable.listFields = pELF->getXFRecords(xfStruct.fileType, nId, xfStruct.xLoc);
    xfTable.nSize = (nRowSize > 0) ? nRowSize : _getELFXFRecordsSize(xfTable.listFields);
    _appendELFXFDataSt(&xfTable, nId, bIs64, pELF->getArch());

    return xfTable;
}

static QList<QString> _getELFSectionNames(XELF *pELF)
{
    QList<QString> listResult;
    QList<XELF_DEF::Elf_Shdr> listShdrs = pELF->getElf_ShdrList(-1);
    quint32 nStrIdx = pELF->getSectionStringTable();

    if (nStrIdx < (quint32)listShdrs.count()) {
        qint64 nStrtabOffset = (qint64)listShdrs.at(nStrIdx).sh_offset;
        qint64 nStrtabSize = (qint64)listShdrs.at(nStrIdx).sh_size;

        for (qint32 i = 0; i < listShdrs.count(); i++) {
            const XELF_DEF::Elf_Shdr &shdr = listShdrs.at(i);
            listResult.append(pELF->getStringFromIndex(nStrtabOffset, nStrtabSize, shdr.sh_name));
        }
    } else {
        for (qint32 i = 0; i < listShdrs.count(); i++) {
            listResult.append(QString::number(i));
        }
    }

    return listResult;
}

static qint32 _findELFSectionByOffsetAndType(const QList<XELF_DEF::Elf_Shdr> &listShdrs, qint64 nOffset, quint32 nType1, quint32 nType2)
{
    qint32 nResult = -1;

    for (qint32 i = 0; i < listShdrs.count(); i++) {
        const XELF_DEF::Elf_Shdr &shdr = listShdrs.at(i);

        if (((qint64)shdr.sh_offset == nOffset) && ((shdr.sh_type == nType1) || ((nType2 != XELF_DEF::S_SHT_NULL) && (shdr.sh_type == nType2)))) {
            nResult = i;
            break;
        }
    }

    return nResult;
}

static QList<QString> _getELFSymbolNames(XELF *pELF, const QList<XELF_DEF::Elf_Shdr> &listShdrs, const QList<QString> &listSectionNames, qint64 nTableOffset,
                                         qint32 nRows, qint64 nSize, bool bIs64)
{
    QList<QString> listResult;
    qint32 nSymSection = _findELFSectionByOffsetAndType(listShdrs, nTableOffset, XELF_DEF::S_SHT_SYMTAB, XELF_DEF::S_SHT_DYNSYM);
    qint64 nStringTableOffset = -1;
    qint64 nStringTableSize = 0;

    if (nSymSection != -1) {
        const XELF_DEF::Elf_Shdr &symShdr = listShdrs.at(nSymSection);

        if (symShdr.sh_link < (quint32)listShdrs.count()) {
            const XELF_DEF::Elf_Shdr &strShdr = listShdrs.at((qint32)symShdr.sh_link);
            nStringTableOffset = (qint64)strShdr.sh_offset;
            nStringTableSize = (qint64)strShdr.sh_size;
        }
    }

    QList<XELF_DEF::Elf_Sym> listSymbols = pELF->getElf_SymList(nTableOffset, nSize);
    qint32 nCount = qMin(nRows, listSymbols.count());

    for (qint32 i = 0; i < nCount; i++) {
        const XELF_DEF::Elf_Sym &symbol = listSymbols.at(i);
        QString sName;

        if ((symbol.st_name != 0) && (nStringTableOffset >= 0)) {
            sName = pELF->getStringFromIndex(nStringTableOffset, nStringTableSize, symbol.st_name);
        }

        if (sName.isEmpty() && ((symbol.st_info & 0x0F) == 3) && (symbol.st_shndx < (quint32)listSectionNames.count())) {
            sName = listSectionNames.at((qint32)symbol.st_shndx);
        }

        listResult.append(sName);
    }

    for (qint32 i = nCount; i < nRows; i++) {
        listResult.append(QString());
    }

    Q_UNUSED(bIs64)

    return listResult;
}

static QString _getELFSymbolSectionName(const QList<QString> &listSectionNames, quint16 nSectionIndex)
{
    QString sResult;

    if (nSectionIndex == XELF_DEF::S_SHN_UNDEF) {
        sResult = "*UND*";
    } else if (nSectionIndex == XELF_DEF::S_SHN_ABS) {
        sResult = "*ABS*";
    } else if (nSectionIndex == XELF_DEF::S_SHN_COMMON) {
        sResult = "*COM*";
    } else if (nSectionIndex == XELF_DEF::S_SHN_XINDEX) {
        sResult = "*XINDEX*";
    } else if (nSectionIndex < (quint16)listSectionNames.count()) {
        sResult = listSectionNames.at(nSectionIndex);
    } else {
        sResult = QString::number(nSectionIndex);
    }

    return sResult;
}

static QList<QString> _getELFSymbolSectionNames(XELF *pELF, const QList<QString> &listSectionNames, qint64 nTableOffset, qint32 nRows, qint64 nSize)
{
    QList<QString> listResult;
    QList<XELF_DEF::Elf_Sym> listSymbols = pELF->getElf_SymList(nTableOffset, nSize);
    qint32 nCount = qMin(nRows, listSymbols.count());

    for (qint32 i = 0; i < nCount; i++) {
        listResult.append(_getELFSymbolSectionName(listSectionNames, listSymbols.at(i).st_shndx));
    }

    for (qint32 i = nCount; i < nRows; i++) {
        listResult.append(QString());
    }

    return listResult;
}

static QList<QString> _getELFRelocationSymbolNames(XELF *pELF, const QList<XELF_DEF::Elf_Shdr> &listShdrs, const QList<QString> &listSectionNames, qint64 nTableOffset,
                                                   qint32 nRows, qint64 nSize, bool bIs64, bool bIsRela)
{
    QList<QString> listResult;
    qint32 nRelSection = _findELFSectionByOffsetAndType(listShdrs, nTableOffset, bIsRela ? XELF_DEF::S_SHT_RELA : XELF_DEF::S_SHT_REL, XELF_DEF::S_SHT_NULL);
    QList<QString> listSymbolNames;

    if (nRelSection != -1) {
        const XELF_DEF::Elf_Shdr &relShdr = listShdrs.at(nRelSection);

        if (relShdr.sh_link < (quint32)listShdrs.count()) {
            const XELF_DEF::Elf_Shdr &symShdr = listShdrs.at((qint32)relShdr.sh_link);
            qint64 nSymRowSize = symShdr.sh_entsize ? (qint64)symShdr.sh_entsize : (bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym));
            qint32 nSymRows = (nSymRowSize > 0) ? (qint32)(symShdr.sh_size / nSymRowSize) : 0;

            if ((nSymRows > 0) && (nSymRowSize > 0)) {
                listSymbolNames = _getELFSymbolNames(pELF, listShdrs, listSectionNames, (qint64)symShdr.sh_offset, nSymRows, (qint64)symShdr.sh_size, bIs64);
            }
        }
    }

    if (bIsRela) {
        if (bIs64) {
            QList<XELF_DEF::Elf64_Rela> listRela = pELF->getElf64_RelaList(nTableOffset, nSize);
            qint32 nCount = qMin(nRows, listRela.count());

            for (qint32 i = 0; i < nCount; i++) {
                quint64 nSymbol = S_ELF64_R_SYM(listRela.at(i).r_info);
                listResult.append((nSymbol < (quint64)listSymbolNames.count()) ? listSymbolNames.at((qint32)nSymbol) : QString());
            }
        } else {
            QList<XELF_DEF::Elf32_Rela> listRela = pELF->getElf32_RelaList(nTableOffset, nSize);
            qint32 nCount = qMin(nRows, listRela.count());

            for (qint32 i = 0; i < nCount; i++) {
                quint32 nSymbol = S_ELF32_R_SYM(listRela.at(i).r_info);
                listResult.append((nSymbol < (quint32)listSymbolNames.count()) ? listSymbolNames.at((qint32)nSymbol) : QString());
            }
        }
    } else {
        if (bIs64) {
            QList<XELF_DEF::Elf64_Rel> listRel = pELF->getElf64_RelList(nTableOffset, nSize);
            qint32 nCount = qMin(nRows, listRel.count());

            for (qint32 i = 0; i < nCount; i++) {
                quint64 nSymbol = S_ELF64_R_SYM(listRel.at(i).r_info);
                listResult.append((nSymbol < (quint64)listSymbolNames.count()) ? listSymbolNames.at((qint32)nSymbol) : QString());
            }
        } else {
            QList<XELF_DEF::Elf32_Rel> listRel = pELF->getElf32_RelList(nTableOffset, nSize);
            qint32 nCount = qMin(nRows, listRel.count());

            for (qint32 i = 0; i < nCount; i++) {
                quint32 nSymbol = S_ELF32_R_SYM(listRel.at(i).r_info);
                listResult.append((nSymbol < (quint32)listSymbolNames.count()) ? listSymbolNames.at((qint32)nSymbol) : QString());
            }
        }
    }

    for (qint32 i = listResult.count(); i < nRows; i++) {
        listResult.append(QString());
    }

    return listResult;
}

void XELF::_appendNotesTable(QList<XFHEADER> &listResult, const XFSTRUCT &xfStruct, qint64 nOffset, qint64 nSize, const QString &sParentTag)
{
    if ((nOffset <= 0) || (nSize <= 0) || !checkOffsetSize(nOffset, qMin(nSize, (qint64)12))) {
        return;
    }

    bool bIsBigEndian = isBigEndian();
    QList<NOTE> listNotes = _getNotes(nOffset, nSize, bIsBigEndian);

    if (listNotes.isEmpty()) {
        return;
    }

    XFHEADER xfTable = {};
    xfTable.sParentTag = sParentTag;
    xfTable.fileType = xfStruct.fileType;
    xfTable.structID = static_cast<XBinary::STRUCTID>(STRUCTID_ELF_NOTE);
    xfTable.xLoc = offsetToLoc(listNotes.first().nOffset);
    xfTable.xfType = XFTYPE_TABLE;
    xfTable.listFields = getXFRecords(xfStruct.fileType, STRUCTID_ELF_NOTE, xfTable.xLoc);

    for (qint32 i = 0; i < listNotes.count(); i++) {
        xfTable.listRowLocations.append(listNotes.at(i).nOffset);
        xfTable.listRowNames.append(listNotes.at(i).sName);
    }

    xfTable.sTag = xfHeaderToTag(xfTable, structIDToString(STRUCTID_ELF_NOTE), sParentTag);
    listResult.append(xfTable);
}

void XELF::_appendInterpHeader(QList<XFHEADER> &listResult, const XFSTRUCT &xfStruct, qint64 nOffset, const QString &sParentTag)
{
    if ((nOffset <= 0) || !checkOffsetSize(nOffset, 1)) {
        return;
    }

    QString sInterp = read_ansiString(nOffset);

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = xfStruct.fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_ELF_INTERP);
    xfHeader.xLoc = offsetToLoc(nOffset);
    xfHeader.nSize = sInterp.size() + 1;
    xfHeader.xfType = XFTYPE_HEADER;
    xfHeader.listFields = getXFRecords(xfStruct.fileType, STRUCTID_ELF_INTERP, xfHeader.xLoc);
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_ELF_INTERP), sParentTag);
    listResult.append(xfHeader);
}

QList<XBinary::XFHEADER> XELF::getXFHeaders(const XFSTRUCT &xfStruct, PDSTRUCT *pPdStruct)
{
    QList<XBinary::XFHEADER> listResult;

    bool bIs64 = is64();
    quint32 nEhdrID = bIs64 ? STRUCTID_ELF_EHDR64 : STRUCTID_ELF_EHDR32;
    quint32 nPhdrID = bIs64 ? STRUCTID_ELF_PHDR64 : STRUCTID_ELF_PHDR32;
    quint32 nShdrID = bIs64 ? STRUCTID_ELF_SHDR64 : STRUCTID_ELF_SHDR32;
    quint32 nDynID = bIs64 ? STRUCTID_ELF_DYN64 : STRUCTID_ELF_DYN32;
    quint32 nSymID = bIs64 ? STRUCTID_ELF_SYM64 : STRUCTID_ELF_SYM32;
    quint32 nRelID = bIs64 ? STRUCTID_ELF_REL64 : STRUCTID_ELF_REL32;
    quint32 nRelaID = bIs64 ? STRUCTID_ELF_RELA64 : STRUCTID_ELF_RELA32;

    quint32 nStructID = xfStruct.nStructID;

    if (nStructID == 0) {
        // Root: ELF header
        XFSTRUCT ehdrStruct = xfStruct;
        ehdrStruct.nStructID = nEhdrID;
        ehdrStruct.xLoc = offsetToLoc(getEhdrOffset());
        listResult.append(getXFHeaders(ehdrStruct, pPdStruct));
    } else if ((nStructID == STRUCTID_ELF_EHDR32) || (nStructID == STRUCTID_ELF_EHDR64)) {
        XFHEADER xfHeader = {};
        xfHeader.sParentTag = xfStruct.sParent;
        xfHeader.fileType = xfStruct.fileType;
        xfHeader.structID = static_cast<XBinary::STRUCTID>(nStructID);
        xfHeader.xLoc = xfStruct.xLoc;
        xfHeader.xfType = XFTYPE_HEADER;
        xfHeader.listFields = getXFRecords(xfStruct.fileType, nStructID, xfStruct.xLoc);
        xfHeader.nSize = _getELFXFRecordsSize(xfHeader.listFields);
        _appendELFXFDataSt(&xfHeader, nStructID, bIs64, getArch());
        xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(nStructID), xfHeader.sParentTag);
        listResult.append(xfHeader);

        if (xfStruct.bIsParent) {
            quint16 nPhNum = bIs64 ? getHdr64_phnum() : getHdr32_phnum();
            quint64 nPhOff = bIs64 ? getHdr64_phoff() : getHdr32_phoff();
            quint16 nPhEntSize = bIs64 ? getHdr64_phentsize() : getHdr32_phentsize();

            if ((nPhNum > 0) && (nPhOff > 0)) {
                XFSTRUCT phdrStruct = xfStruct;
                phdrStruct.sParent = xfHeader.sTag;
                phdrStruct.nStructID = nPhdrID;
                phdrStruct.xLoc = offsetToLoc((qint64)nPhOff);
                phdrStruct.nSize = nPhEntSize;
                phdrStruct.nCount = nPhNum;
                listResult.append(getXFHeaders(phdrStruct, pPdStruct));
            }

            quint32 nShNum = getNumberOfSections();
            quint64 nShOff = bIs64 ? getHdr64_shoff() : getHdr32_shoff();
            quint16 nShEntSize = bIs64 ? getHdr64_shentsize() : getHdr32_shentsize();

            if ((nShNum > 0) && (nShOff > 0)) {
                XFSTRUCT shdrStruct = xfStruct;
                shdrStruct.sParent = xfHeader.sTag;
                shdrStruct.nStructID = nShdrID;
                shdrStruct.xLoc = offsetToLoc((qint64)nShOff);
                shdrStruct.nSize = nShEntSize;
                shdrStruct.nCount = (qint32)nShNum;
                listResult.append(getXFHeaders(shdrStruct, pPdStruct));
            }
        }
    } else if ((nStructID == STRUCTID_ELF_PHDR32) || (nStructID == STRUCTID_ELF_PHDR64)) {
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint32 nRows = xfStruct.nCount > 0 ? xfStruct.nCount : (qint32)(bIs64 ? getHdr64_phnum() : getHdr32_phnum());
        qint64 nRowSize = xfStruct.nSize > 0 ? xfStruct.nSize : (bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Phdr) : (qint64)sizeof(XELF_DEF::Elf32_Phdr));

        if ((nOffset != -1) && (nRows > 0)) {
            XFHEADER xfTable = _createELFXFTable(this, xfStruct, nStructID, nRowSize, bIs64);
            QMap<quint64, QString> mapProgramTypes = getProgramTypesS(getIdent_osabi(), getArch());
            bool bIsBigEndian = isBigEndian();

            for (qint32 i = 0; i < nRows; i++) {
                qint64 nRowOffset = nOffset + i * nRowSize;
                xfTable.listRowLocations.append(nRowOffset);
                xfTable.listRowNames.append(mapProgramTypes.value(read_uint32(nRowOffset + offsetof(XELF_DEF::Elf32_Phdr, p_type), bIsBigEndian)));
            }
            xfTable.sTag = xfHeaderToTag(xfTable, structIDToString(nStructID), xfTable.sParentTag);
            listResult.append(xfTable);

            if (xfStruct.bIsParent) {
                bool bSectionsPresent = isSectionsTablePresent();

                for (qint32 i = 0; i < xfTable.listRowLocations.count(); i++) {
                    qint64 nRowOffset = xfTable.listRowLocations.at(i);
                    quint32 nType = read_uint32(nRowOffset + offsetof(XELF_DEF::Elf32_Phdr, p_type), bIsBigEndian);

                    qint64 nSegOffset = bIs64 ? read_uint64(nRowOffset + offsetof(XELF_DEF::Elf64_Phdr, p_offset), bIsBigEndian)
                                              : read_uint32(nRowOffset + offsetof(XELF_DEF::Elf32_Phdr, p_offset), bIsBigEndian);
                    qint64 nSegSize = bIs64 ? read_uint64(nRowOffset + offsetof(XELF_DEF::Elf64_Phdr, p_filesz), bIsBigEndian)
                                            : read_uint32(nRowOffset + offsetof(XELF_DEF::Elf32_Phdr, p_filesz), bIsBigEndian);

                    if (nType == XELF_DEF::S_PT_INTERP) {
                        // .interp has no distinct section type, so always surface it from the program header
                        _appendInterpHeader(listResult, xfStruct, nSegOffset, xfTable.sTag);
                    } else if ((nType == XELF_DEF::S_PT_DYNAMIC) && !bSectionsPresent) {
                        qint64 nDynamicRowSize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Dyn) : (qint64)sizeof(XELF_DEF::Elf32_Dyn);
                        qint32 nDynamicRows = (nDynamicRowSize > 0) ? (qint32)(nSegSize / nDynamicRowSize) : 0;

                        if ((nDynamicRows > 0) && checkOffsetSize(nSegOffset, nDynamicRows * nDynamicRowSize)) {
                            XFSTRUCT dynStruct = xfStruct;
                            dynStruct.sParent = xfTable.sTag;
                            dynStruct.nStructID = nDynID;
                            dynStruct.xLoc = offsetToLoc(nSegOffset);
                            dynStruct.nSize = nDynamicRowSize;
                            dynStruct.nCount = nDynamicRows;
                            listResult.append(getXFHeaders(dynStruct, pPdStruct));
                        }
                    } else if ((nType == XELF_DEF::S_PT_NOTE) && !bSectionsPresent) {
                        _appendNotesTable(listResult, xfStruct, nSegOffset, nSegSize, xfTable.sTag);
                    }
                }
            }
        }
    } else if ((nStructID == STRUCTID_ELF_SHDR32) || (nStructID == STRUCTID_ELF_SHDR64)) {
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint32 nRows = xfStruct.nCount > 0 ? xfStruct.nCount : (qint32)getNumberOfSections();
        qint64 nRowSize = xfStruct.nSize > 0 ? xfStruct.nSize : (bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Shdr) : (qint64)sizeof(XELF_DEF::Elf32_Shdr));

        if ((nOffset != -1) && (nRows > 0)) {
            QList<QString> listNames = _getELFSectionNames(this);
            QList<XELF_DEF::Elf_Shdr> listShdrs = getElf_ShdrList(-1);

            XFHEADER xfTable = _createELFXFTable(this, xfStruct, nStructID, nRowSize, bIs64);
            for (qint32 i = 0; i < nRows; i++) {
                xfTable.listRowLocations.append(nOffset + i * nRowSize);
                if (i < listNames.count()) {
                    xfTable.listRowNames.append(listNames.at(i));
                }
            }
            xfTable.sTag = xfHeaderToTag(xfTable, structIDToString(nStructID), xfTable.sParentTag);
            listResult.append(xfTable);

            if (xfStruct.bIsParent) {
                qint32 nShdrCount = qMin(nRows, listShdrs.count());

                for (qint32 i = 0; i < nShdrCount; i++) {
                    const XELF_DEF::Elf_Shdr &shdr = listShdrs.at(i);
                    quint32 nChildStructID = STRUCTID_UNKNOWN;
                    qint64 nDefaultRowSize = 0;

                    if (shdr.sh_type == XELF_DEF::S_SHT_DYNAMIC) {
                        nChildStructID = nDynID;
                        nDefaultRowSize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Dyn) : (qint64)sizeof(XELF_DEF::Elf32_Dyn);
                    } else if ((shdr.sh_type == XELF_DEF::S_SHT_SYMTAB) || (shdr.sh_type == XELF_DEF::S_SHT_DYNSYM)) {
                        nChildStructID = nSymID;
                        nDefaultRowSize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);
                    } else if (shdr.sh_type == XELF_DEF::S_SHT_REL) {
                        nChildStructID = nRelID;
                        nDefaultRowSize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Rel) : (qint64)sizeof(XELF_DEF::Elf32_Rel);
                    } else if (shdr.sh_type == XELF_DEF::S_SHT_RELA) {
                        nChildStructID = nRelaID;
                        nDefaultRowSize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Rela) : (qint64)sizeof(XELF_DEF::Elf32_Rela);
                    } else if (shdr.sh_type == XELF_DEF::S_SHT_NOTE) {
                        // Notes are variable-length; walked by a dedicated helper
                        _appendNotesTable(listResult, xfStruct, (qint64)shdr.sh_offset, (qint64)shdr.sh_size, xfTable.sTag);
                        continue;
                    }

                    qint64 nChildRowSize = shdr.sh_entsize ? (qint64)shdr.sh_entsize : nDefaultRowSize;
                    qint32 nChildRows = (nChildRowSize > 0) ? (qint32)(shdr.sh_size / nChildRowSize) : 0;

                    if ((nChildStructID != STRUCTID_UNKNOWN) && (nChildRows > 0) && checkOffsetSize(shdr.sh_offset, nChildRows * nChildRowSize)) {
                        XFSTRUCT childStruct = xfStruct;
                        childStruct.sParent = xfTable.sTag;
                        childStruct.nStructID = nChildStructID;
                        childStruct.xLoc = offsetToLoc((qint64)shdr.sh_offset);
                        childStruct.nSize = nChildRowSize;
                        childStruct.nCount = nChildRows;
                        listResult.append(getXFHeaders(childStruct, pPdStruct));
                    }
                }
            }
        }
    } else if ((nStructID == STRUCTID_ELF_DYN32) || (nStructID == STRUCTID_ELF_DYN64) || (nStructID == STRUCTID_ELF_SYM32) || (nStructID == STRUCTID_ELF_SYM64) ||
               (nStructID == STRUCTID_ELF_REL32) || (nStructID == STRUCTID_ELF_REL64) || (nStructID == STRUCTID_ELF_RELA32) || (nStructID == STRUCTID_ELF_RELA64)) {
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint32 nRows = xfStruct.nCount;
        qint64 nRowSize = xfStruct.nSize;

        if (nRowSize <= 0) {
            nRowSize = _getELFXFRecordsSize(getXFRecords(xfStruct.fileType, nStructID, xfStruct.xLoc));
        }

        if ((nOffset != -1) && (nRows > 0) && (nRowSize > 0)) {
            XFHEADER xfTable = _createELFXFTable(this, xfStruct, nStructID, nRowSize, bIs64);
            qint64 nTotalSize = nRows * nRowSize;

            for (qint32 i = 0; i < nRows; i++) {
                xfTable.listRowLocations.append(nOffset + i * nRowSize);
            }

            if ((nStructID == STRUCTID_ELF_SYM32) || (nStructID == STRUCTID_ELF_SYM64) || (nStructID == STRUCTID_ELF_REL32) || (nStructID == STRUCTID_ELF_REL64) ||
                (nStructID == STRUCTID_ELF_RELA32) || (nStructID == STRUCTID_ELF_RELA64)) {
                QList<XELF_DEF::Elf_Shdr> listShdrs = getElf_ShdrList(-1);
                QList<QString> listSectionNames = _getELFSectionNames(this);

                if ((nStructID == STRUCTID_ELF_SYM32) || (nStructID == STRUCTID_ELF_SYM64)) {
                    xfTable.listRowNames = _getELFSymbolNames(this, listShdrs, listSectionNames, nOffset, nRows, nTotalSize, bIs64);

                    XBinary::XFCOLUMN xfColumn = {};
                    xfColumn.sName = "Section";
                    xfColumn.listValues = _getELFSymbolSectionNames(this, listSectionNames, nOffset, nRows, nTotalSize);
                    xfTable.listExtraColumns.append(xfColumn);
                } else if ((nStructID == STRUCTID_ELF_REL32) || (nStructID == STRUCTID_ELF_REL64)) {
                    xfTable.listRowNames = _getELFRelocationSymbolNames(this, listShdrs, listSectionNames, nOffset, nRows, nTotalSize, bIs64, false);
                } else if ((nStructID == STRUCTID_ELF_RELA32) || (nStructID == STRUCTID_ELF_RELA64)) {
                    xfTable.listRowNames = _getELFRelocationSymbolNames(this, listShdrs, listSectionNames, nOffset, nRows, nTotalSize, bIs64, true);
                }
            }

            xfTable.sTag = xfHeaderToTag(xfTable, structIDToString(nStructID), xfTable.sParentTag);
            listResult.append(xfTable);
        }
    } else if (nStructID == STRUCTID_ELF_NOTE) {
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint64 nSize = xfStruct.nSize;

        if ((nOffset == -1) || (nSize <= 0)) {
            // Fallback: locate the first PT_NOTE segment / SHT_NOTE section
            QList<NOTE> listNotes = getNotes();

            if (!listNotes.isEmpty()) {
                _appendNotesTable(listResult, xfStruct, listNotes.first().nOffset, (listNotes.last().nOffset + listNotes.last().nSize) - listNotes.first().nOffset,
                                  xfStruct.sParent);
            }
        } else {
            _appendNotesTable(listResult, xfStruct, nOffset, nSize, xfStruct.sParent);
        }
    } else if (nStructID == STRUCTID_ELF_INTERP) {
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);

        if (nOffset == -1) {
            OS_STRING osInterp = getProgramInterpreterName();
            nOffset = osInterp.nOffset;
        }

        if (nOffset != -1) {
            _appendInterpHeader(listResult, xfStruct, nOffset, xfStruct.sParent);
        }
    }

    return listResult;
}

// ---------------------------------------------------------------------------------------------------------------------
// Notes, relocations, symbols with versions and dynamic records (typed iterators)
// ---------------------------------------------------------------------------------------------------------------------

// clang-format off
XBinary::XIDSTRING _TABLE_XELF_NoteTypes_GNU[] = {
    {1, "GNU_ABI_TAG"},
    {2, "GNU_HWCAP"},
    {3, "GNU_BUILD_ID"},
    {4, "GNU_GOLD_VERSION"},
    {5, "GNU_PROPERTY_TYPE_0"},
};

XBinary::XIDSTRING _TABLE_XELF_NoteTypes_Core[] = {
    {1,          "PRSTATUS"},
    {2,          "PRFPREG"},
    {3,          "PRPSINFO"},
    {4,          "TASKSTRUCT"},
    {6,          "AUXV"},
    {0x200,      "386_TLS"},
    {0x202,      "X86_XSTATE"},
    {0x53494749, "SIGINFO"},
    {0x46494c45, "FILE"},
};

XBinary::XIDSTRING _TABLE_XELF_GnuPropertyTypes[] = {
    {1,          "STACK_SIZE"},
    {2,          "NO_COPY_ON_PROTECTED"},
    {0xc0000000, "AARCH64_FEATURE_1_AND"},
    {0xc0000002, "X86_FEATURE_1_AND"},
    {0xc0008002, "X86_ISA_1_NEEDED"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Ext[] = {
    {0,          "NULL"},
    {1,          "NEEDED"},
    {2,          "PLTRELSZ"},
    {3,          "PLTGOT"},
    {4,          "HASH"},
    {5,          "STRTAB"},
    {6,          "SYMTAB"},
    {7,          "RELA"},
    {8,          "RELASZ"},
    {9,          "RELAENT"},
    {10,         "STRSZ"},
    {11,         "SYMENT"},
    {12,         "INIT"},
    {13,         "FINI"},
    {14,         "SONAME"},
    {15,         "RPATH"},
    {16,         "SYMBOLIC"},
    {17,         "REL"},
    {18,         "RELSZ"},
    {19,         "RELENT"},
    {20,         "PLTREL"},
    {21,         "DEBUG"},
    {22,         "TEXTREL"},
    {23,         "JMPREL"},
    {24,         "BIND_NOW"},
    {25,         "INIT_ARRAY"},
    {26,         "FINI_ARRAY"},
    {27,         "INIT_ARRAYSZ"},
    {28,         "FINI_ARRAYSZ"},
    {29,         "RUNPATH"},
    {30,         "FLAGS"},
    {32,         "PREINIT_ARRAY"},
    {33,         "PREINIT_ARRAYSZ"},
    {34,         "SYMTAB_SHNDX"},
    {35,         "RELRSZ"},
    {36,         "RELR"},
    {37,         "RELRENT"},
    {0x6000000f, "ANDROID_REL"},
    {0x60000010, "ANDROID_RELSZ"},
    {0x60000011, "ANDROID_RELA"},
    {0x60000012, "ANDROID_RELASZ"},
    {0x6fffe000, "ANDROID_RELR"},
    {0x6fffe001, "ANDROID_RELRSZ"},
    {0x6fffe003, "ANDROID_RELRENT"},
    {0x6ffffdf5, "GNU_PRELINKED"},
    {0x6ffffdf6, "GNU_CONFLICTSZ"},
    {0x6ffffdf7, "GNU_LIBLISTSZ"},
    {0x6ffffdf8, "CHECKSUM"},
    {0x6ffffdf9, "PLTPADSZ"},
    {0x6ffffdfa, "MOVEENT"},
    {0x6ffffdfb, "MOVESZ"},
    {0x6ffffdfc, "FEATURE"},
    {0x6ffffdfd, "POSFLAG_1"},
    {0x6ffffdfe, "SYMINSZ"},
    {0x6ffffdff, "SYMINENT"},
    {0x6ffffef5, "GNU_HASH"},
    {0x6ffffef6, "TLSDESC_PLT"},
    {0x6ffffef7, "TLSDESC_GOT"},
    {0x6ffffef8, "GNU_CONFLICT"},
    {0x6ffffef9, "GNU_LIBLIST"},
    {0x6ffffefa, "CONFIG"},
    {0x6ffffefb, "DEPAUDIT"},
    {0x6ffffefc, "AUDIT"},
    {0x6ffffefd, "PLTPAD"},
    {0x6ffffefe, "MOVETAB"},
    {0x6ffffeff, "SYMINFO"},
    {0x6ffffff0, "VERSYM"},
    {0x6ffffff9, "RELACOUNT"},
    {0x6ffffffa, "RELCOUNT"},
    {0x6ffffffb, "FLAGS_1"},
    {0x6ffffffc, "VERDEF"},
    {0x6ffffffd, "VERDEFNUM"},
    {0x6ffffffe, "VERNEED"},
    {0x6fffffff, "VERNEEDNUM"},
    {0x7ffffffd, "AUXILIARY"},
    {0x7ffffffe, "USED"},
    {0x7fffffff, "FILTER"},
};

// Checked before _TABLE_XELF_DynamicTags_MIPS (which names 0x70000035 MIPS_RLD_VERSION)
XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Ext_MIPS[] = {
    {0x70000035, "MIPS_RLD_MAP_REL"},
    {0x70000036, "MIPS_XHASH"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Ext_AARCH64[] = {
    {0x70000001, "AARCH64_BTI_PLT"},
    {0x70000003, "AARCH64_PAC_PLT"},
    {0x70000005, "AARCH64_VARIANT_PCS"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Ext_PPC[] = {
    {0x70000000, "PPC_GOT"},
    {0x70000001, "PPC_OPT"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Ext_PPC64[] = {
    {0x70000000, "PPC64_GLINK"},
    {0x70000001, "PPC64_OPD"},
    {0x70000002, "PPC64_OPDSZ"},
    {0x70000003, "PPC64_OPT"},
};

XBinary::XIDSTRING _TABLE_XELF_DynamicTags_Ext_RISCV[] = {
    {0x70000001, "RISCV_VARIANT_CC"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_386_Full[] = {
    {0,  "386_NONE"},
    {1,  "386_32"},
    {2,  "386_PC32"},
    {3,  "386_GOT32"},
    {4,  "386_PLT32"},
    {5,  "386_COPY"},
    {6,  "386_GLOB_DAT"},
    {7,  "386_JUMP_SLOT"},
    {8,  "386_RELATIVE"},
    {9,  "386_GOTOFF"},
    {10, "386_GOTPC"},
    {11, "386_32PLT"},
    {14, "386_TLS_TPOFF"},
    {15, "386_TLS_IE"},
    {16, "386_TLS_GOTIE"},
    {17, "386_TLS_LE"},
    {18, "386_TLS_GD"},
    {19, "386_TLS_LDM"},
    {20, "386_16"},
    {21, "386_PC16"},
    {22, "386_8"},
    {23, "386_PC8"},
    {24, "386_TLS_GD_32"},
    {25, "386_TLS_GD_PUSH"},
    {26, "386_TLS_GD_CALL"},
    {27, "386_TLS_GD_POP"},
    {28, "386_TLS_LDM_32"},
    {29, "386_TLS_LDM_PUSH"},
    {30, "386_TLS_LDM_CALL"},
    {31, "386_TLS_LDM_POP"},
    {32, "386_TLS_LDO_32"},
    {33, "386_TLS_IE_32"},
    {34, "386_TLS_LE_32"},
    {35, "386_TLS_DTPMOD32"},
    {36, "386_TLS_DTPOFF32"},
    {37, "386_TLS_TPOFF32"},
    {38, "386_SIZE32"},
    {39, "386_TLS_GOTDESC"},
    {40, "386_TLS_DESC_CALL"},
    {41, "386_TLS_DESC"},
    {42, "386_IRELATIVE"},
    {43, "386_GOT32X"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_X86_64_Full[] = {
    {0,  "X86_64_NONE"},
    {1,  "X86_64_64"},
    {2,  "X86_64_PC32"},
    {3,  "X86_64_GOT32"},
    {4,  "X86_64_PLT32"},
    {5,  "X86_64_COPY"},
    {6,  "X86_64_GLOB_DAT"},
    {7,  "X86_64_JUMP_SLOT"},
    {8,  "X86_64_RELATIVE"},
    {9,  "X86_64_GOTPCREL"},
    {10, "X86_64_32"},
    {11, "X86_64_32S"},
    {12, "X86_64_16"},
    {13, "X86_64_PC16"},
    {14, "X86_64_8"},
    {15, "X86_64_PC8"},
    {16, "X86_64_DTPMOD64"},
    {17, "X86_64_DTPOFF64"},
    {18, "X86_64_TPOFF64"},
    {19, "X86_64_TLSGD"},
    {20, "X86_64_TLSLD"},
    {21, "X86_64_DTPOFF32"},
    {22, "X86_64_GOTTPOFF"},
    {23, "X86_64_TPOFF32"},
    {24, "X86_64_PC64"},
    {25, "X86_64_GOTOFF64"},
    {26, "X86_64_GOTPC32"},
    {27, "X86_64_GOT64"},
    {28, "X86_64_GOTPCREL64"},
    {29, "X86_64_GOTPC64"},
    {30, "X86_64_GOTPLT64"},
    {31, "X86_64_PLTOFF64"},
    {32, "X86_64_SIZE32"},
    {33, "X86_64_SIZE64"},
    {34, "X86_64_GOTPC32_TLSDESC"},
    {35, "X86_64_TLSDESC_CALL"},
    {36, "X86_64_TLSDESC"},
    {37, "X86_64_IRELATIVE"},
    {38, "X86_64_RELATIVE64"},
    {41, "X86_64_GOTPCRELX"},
    {42, "X86_64_REX_GOTPCRELX"},
    {43, "X86_64_CODE_4_GOTPCRELX"},
    {44, "X86_64_CODE_4_GOTTPOFF"},
    {45, "X86_64_CODE_4_GOTPC32_TLSDESC"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_ARM[] = {
    {0,   "ARM_NONE"},
    {1,   "ARM_PC24"},
    {2,   "ARM_ABS32"},
    {3,   "ARM_REL32"},
    {4,   "ARM_LDR_PC_G0"},
    {5,   "ARM_ABS16"},
    {6,   "ARM_ABS12"},
    {7,   "ARM_THM_ABS5"},
    {8,   "ARM_ABS8"},
    {9,   "ARM_SBREL32"},
    {10,  "ARM_THM_CALL"},
    {11,  "ARM_THM_PC8"},
    {12,  "ARM_BREL_ADJ"},
    {13,  "ARM_TLS_DESC"},
    {14,  "ARM_THM_SWI8"},
    {15,  "ARM_XPC25"},
    {16,  "ARM_THM_XPC22"},
    {17,  "ARM_TLS_DTPMOD32"},
    {18,  "ARM_TLS_DTPOFF32"},
    {19,  "ARM_TLS_TPOFF32"},
    {20,  "ARM_COPY"},
    {21,  "ARM_GLOB_DAT"},
    {22,  "ARM_JUMP_SLOT"},
    {23,  "ARM_RELATIVE"},
    {24,  "ARM_GOTOFF32"},
    {25,  "ARM_BASE_PREL"},
    {26,  "ARM_GOT_BREL"},
    {27,  "ARM_PLT32"},
    {28,  "ARM_CALL"},
    {29,  "ARM_JUMP24"},
    {30,  "ARM_THM_JUMP24"},
    {31,  "ARM_BASE_ABS"},
    {32,  "ARM_ALU_PCREL_7_0"},
    {33,  "ARM_ALU_PCREL_15_8"},
    {34,  "ARM_ALU_PCREL_23_15"},
    {35,  "ARM_LDR_SBREL_11_0_NC"},
    {36,  "ARM_ALU_SBREL_19_12_NC"},
    {37,  "ARM_ALU_SBREL_27_20_CK"},
    {38,  "ARM_TARGET1"},
    {39,  "ARM_SBREL31"},
    {40,  "ARM_V4BX"},
    {41,  "ARM_TARGET2"},
    {42,  "ARM_PREL31"},
    {43,  "ARM_MOVW_ABS_NC"},
    {44,  "ARM_MOVT_ABS"},
    {45,  "ARM_MOVW_PREL_NC"},
    {46,  "ARM_MOVT_PREL"},
    {47,  "ARM_THM_MOVW_ABS_NC"},
    {48,  "ARM_THM_MOVT_ABS"},
    {49,  "ARM_THM_MOVW_PREL_NC"},
    {50,  "ARM_THM_MOVT_PREL"},
    {51,  "ARM_THM_JUMP19"},
    {52,  "ARM_THM_JUMP6"},
    {53,  "ARM_THM_ALU_PREL_11_0"},
    {54,  "ARM_THM_PC12"},
    {55,  "ARM_ABS32_NOI"},
    {56,  "ARM_REL32_NOI"},
    {57,  "ARM_ALU_PC_G0_NC"},
    {58,  "ARM_ALU_PC_G0"},
    {59,  "ARM_ALU_PC_G1_NC"},
    {60,  "ARM_ALU_PC_G1"},
    {61,  "ARM_ALU_PC_G2"},
    {62,  "ARM_LDR_PC_G1"},
    {63,  "ARM_LDR_PC_G2"},
    {64,  "ARM_LDRS_PC_G0"},
    {65,  "ARM_LDRS_PC_G1"},
    {66,  "ARM_LDRS_PC_G2"},
    {67,  "ARM_LDC_PC_G0"},
    {68,  "ARM_LDC_PC_G1"},
    {69,  "ARM_LDC_PC_G2"},
    {70,  "ARM_ALU_SB_G0_NC"},
    {71,  "ARM_ALU_SB_G0"},
    {72,  "ARM_ALU_SB_G1_NC"},
    {73,  "ARM_ALU_SB_G1"},
    {74,  "ARM_ALU_SB_G2"},
    {75,  "ARM_LDR_SB_G0"},
    {76,  "ARM_LDR_SB_G1"},
    {77,  "ARM_LDR_SB_G2"},
    {78,  "ARM_LDRS_SB_G0"},
    {79,  "ARM_LDRS_SB_G1"},
    {80,  "ARM_LDRS_SB_G2"},
    {81,  "ARM_LDC_SB_G0"},
    {82,  "ARM_LDC_SB_G1"},
    {83,  "ARM_LDC_SB_G2"},
    {84,  "ARM_MOVW_BREL_NC"},
    {85,  "ARM_MOVT_BREL"},
    {86,  "ARM_MOVW_BREL"},
    {87,  "ARM_THM_MOVW_BREL_NC"},
    {88,  "ARM_THM_MOVT_BREL"},
    {89,  "ARM_THM_MOVW_BREL"},
    {90,  "ARM_TLS_GOTDESC"},
    {91,  "ARM_TLS_CALL"},
    {92,  "ARM_TLS_DESCSEQ"},
    {93,  "ARM_THM_TLS_CALL"},
    {94,  "ARM_PLT32_ABS"},
    {95,  "ARM_GOT_ABS"},
    {96,  "ARM_GOT_PREL"},
    {97,  "ARM_GOT_BREL12"},
    {98,  "ARM_GOTOFF12"},
    {99,  "ARM_GOTRELAX"},
    {100, "ARM_GNU_VTENTRY"},
    {101, "ARM_GNU_VTINHERIT"},
    {102, "ARM_THM_JUMP11"},
    {103, "ARM_THM_JUMP8"},
    {104, "ARM_TLS_GD32"},
    {105, "ARM_TLS_LDM32"},
    {106, "ARM_TLS_LDO32"},
    {107, "ARM_TLS_IE32"},
    {108, "ARM_TLS_LE32"},
    {109, "ARM_TLS_LDO12"},
    {110, "ARM_TLS_LE12"},
    {111, "ARM_TLS_IE12GP"},
    {129, "ARM_THM_TLS_DESCSEQ16"},
    {130, "ARM_THM_TLS_DESCSEQ32"},
    {160, "ARM_IRELATIVE"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_AARCH64[] = {
    {0,    "AARCH64_NONE"},
    {257,  "AARCH64_ABS64"},
    {258,  "AARCH64_ABS32"},
    {259,  "AARCH64_ABS16"},
    {260,  "AARCH64_PREL64"},
    {261,  "AARCH64_PREL32"},
    {262,  "AARCH64_PREL16"},
    {263,  "AARCH64_MOVW_UABS_G0"},
    {264,  "AARCH64_MOVW_UABS_G0_NC"},
    {265,  "AARCH64_MOVW_UABS_G1"},
    {266,  "AARCH64_MOVW_UABS_G1_NC"},
    {267,  "AARCH64_MOVW_UABS_G2"},
    {268,  "AARCH64_MOVW_UABS_G2_NC"},
    {269,  "AARCH64_MOVW_UABS_G3"},
    {270,  "AARCH64_MOVW_SABS_G0"},
    {271,  "AARCH64_MOVW_SABS_G1"},
    {272,  "AARCH64_MOVW_SABS_G2"},
    {273,  "AARCH64_LD_PREL_LO19"},
    {274,  "AARCH64_ADR_PREL_LO21"},
    {275,  "AARCH64_ADR_PREL_PG_HI21"},
    {276,  "AARCH64_ADR_PREL_PG_HI21_NC"},
    {277,  "AARCH64_ADD_ABS_LO12_NC"},
    {278,  "AARCH64_LDST8_ABS_LO12_NC"},
    {279,  "AARCH64_TSTBR14"},
    {280,  "AARCH64_CONDBR19"},
    {282,  "AARCH64_JUMP26"},
    {283,  "AARCH64_CALL26"},
    {284,  "AARCH64_LDST16_ABS_LO12_NC"},
    {285,  "AARCH64_LDST32_ABS_LO12_NC"},
    {286,  "AARCH64_LDST64_ABS_LO12_NC"},
    {287,  "AARCH64_MOVW_PREL_G0"},
    {288,  "AARCH64_MOVW_PREL_G0_NC"},
    {289,  "AARCH64_MOVW_PREL_G1"},
    {290,  "AARCH64_MOVW_PREL_G1_NC"},
    {291,  "AARCH64_MOVW_PREL_G2"},
    {292,  "AARCH64_MOVW_PREL_G2_NC"},
    {293,  "AARCH64_MOVW_PREL_G3"},
    {299,  "AARCH64_LDST128_ABS_LO12_NC"},
    {300,  "AARCH64_MOVW_GOTOFF_G0"},
    {301,  "AARCH64_MOVW_GOTOFF_G0_NC"},
    {302,  "AARCH64_MOVW_GOTOFF_G1"},
    {303,  "AARCH64_MOVW_GOTOFF_G1_NC"},
    {304,  "AARCH64_MOVW_GOTOFF_G2"},
    {305,  "AARCH64_MOVW_GOTOFF_G2_NC"},
    {306,  "AARCH64_MOVW_GOTOFF_G3"},
    {307,  "AARCH64_GOTREL64"},
    {308,  "AARCH64_GOTREL32"},
    {309,  "AARCH64_GOT_LD_PREL19"},
    {310,  "AARCH64_LD64_GOTOFF_LO15"},
    {311,  "AARCH64_ADR_GOT_PAGE"},
    {312,  "AARCH64_LD64_GOT_LO12_NC"},
    {313,  "AARCH64_LD64_GOTPAGE_LO15"},
    {512,  "AARCH64_TLSGD_ADR_PREL21"},
    {513,  "AARCH64_TLSGD_ADR_PAGE21"},
    {514,  "AARCH64_TLSGD_ADD_LO12_NC"},
    {515,  "AARCH64_TLSGD_MOVW_G1"},
    {516,  "AARCH64_TLSGD_MOVW_G0_NC"},
    {517,  "AARCH64_TLSLD_ADR_PREL21"},
    {518,  "AARCH64_TLSLD_ADR_PAGE21"},
    {519,  "AARCH64_TLSLD_ADD_LO12_NC"},
    {539,  "AARCH64_TLSIE_MOVW_GOTTPREL_G1"},
    {540,  "AARCH64_TLSIE_MOVW_GOTTPREL_G0_NC"},
    {541,  "AARCH64_TLSIE_ADR_GOTTPREL_PAGE21"},
    {542,  "AARCH64_TLSIE_LD64_GOTTPREL_LO12_NC"},
    {543,  "AARCH64_TLSIE_LD_GOTTPREL_PREL19"},
    {544,  "AARCH64_TLSLE_MOVW_TPREL_G2"},
    {545,  "AARCH64_TLSLE_MOVW_TPREL_G1"},
    {546,  "AARCH64_TLSLE_MOVW_TPREL_G1_NC"},
    {547,  "AARCH64_TLSLE_MOVW_TPREL_G0"},
    {548,  "AARCH64_TLSLE_MOVW_TPREL_G0_NC"},
    {549,  "AARCH64_TLSLE_ADD_TPREL_HI12"},
    {550,  "AARCH64_TLSLE_ADD_TPREL_LO12"},
    {551,  "AARCH64_TLSLE_ADD_TPREL_LO12_NC"},
    {560,  "AARCH64_TLSDESC_LD_PREL19"},
    {561,  "AARCH64_TLSDESC_ADR_PREL21"},
    {562,  "AARCH64_TLSDESC_ADR_PAGE21"},
    {563,  "AARCH64_TLSDESC_LD64_LO12"},
    {564,  "AARCH64_TLSDESC_ADD_LO12"},
    {565,  "AARCH64_TLSDESC_OFF_G1"},
    {566,  "AARCH64_TLSDESC_OFF_G0_NC"},
    {567,  "AARCH64_TLSDESC_LDR"},
    {568,  "AARCH64_TLSDESC_ADD"},
    {569,  "AARCH64_TLSDESC_CALL"},
    {1024, "AARCH64_COPY"},
    {1025, "AARCH64_GLOB_DAT"},
    {1026, "AARCH64_JUMP_SLOT"},
    {1027, "AARCH64_RELATIVE"},
    {1028, "AARCH64_TLS_DTPMOD"},
    {1029, "AARCH64_TLS_DTPREL"},
    {1030, "AARCH64_TLS_TPREL"},
    {1031, "AARCH64_TLSDESC"},
    {1032, "AARCH64_IRELATIVE"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_RISCV[] = {
    {0,  "RISCV_NONE"},
    {1,  "RISCV_32"},
    {2,  "RISCV_64"},
    {3,  "RISCV_RELATIVE"},
    {4,  "RISCV_COPY"},
    {5,  "RISCV_JUMP_SLOT"},
    {6,  "RISCV_TLS_DTPMOD32"},
    {7,  "RISCV_TLS_DTPMOD64"},
    {8,  "RISCV_TLS_DTPREL32"},
    {9,  "RISCV_TLS_DTPREL64"},
    {10, "RISCV_TLS_TPREL32"},
    {11, "RISCV_TLS_TPREL64"},
    {12, "RISCV_TLSDESC"},
    {16, "RISCV_BRANCH"},
    {17, "RISCV_JAL"},
    {18, "RISCV_CALL"},
    {19, "RISCV_CALL_PLT"},
    {20, "RISCV_GOT_HI20"},
    {21, "RISCV_TLS_GOT_HI20"},
    {22, "RISCV_TLS_GD_HI20"},
    {23, "RISCV_PCREL_HI20"},
    {24, "RISCV_PCREL_LO12_I"},
    {25, "RISCV_PCREL_LO12_S"},
    {26, "RISCV_HI20"},
    {27, "RISCV_LO12_I"},
    {28, "RISCV_LO12_S"},
    {29, "RISCV_TPREL_HI20"},
    {30, "RISCV_TPREL_LO12_I"},
    {31, "RISCV_TPREL_LO12_S"},
    {32, "RISCV_TPREL_ADD"},
    {33, "RISCV_ADD8"},
    {34, "RISCV_ADD16"},
    {35, "RISCV_ADD32"},
    {36, "RISCV_ADD64"},
    {37, "RISCV_SUB8"},
    {38, "RISCV_SUB16"},
    {39, "RISCV_SUB32"},
    {40, "RISCV_SUB64"},
    {41, "RISCV_GOT32_PCREL"},
    {43, "RISCV_ALIGN"},
    {44, "RISCV_RVC_BRANCH"},
    {45, "RISCV_RVC_JUMP"},
    {51, "RISCV_RELAX"},
    {52, "RISCV_SUB6"},
    {53, "RISCV_SET6"},
    {54, "RISCV_SET8"},
    {55, "RISCV_SET16"},
    {56, "RISCV_SET32"},
    {57, "RISCV_32_PCREL"},
    {58, "RISCV_IRELATIVE"},
    {59, "RISCV_PLT32"},
    {60, "RISCV_SET_ULEB128"},
    {61, "RISCV_SUB_ULEB128"},
    {62, "RISCV_TLSDESC_HI20"},
    {63, "RISCV_TLSDESC_LOAD_LO12"},
    {64, "RISCV_TLSDESC_ADD_LO12"},
    {65, "RISCV_TLSDESC_CALL"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_PPC[] = {
    {0,   "PPC_NONE"},
    {1,   "PPC_ADDR32"},
    {2,   "PPC_ADDR24"},
    {3,   "PPC_ADDR16"},
    {4,   "PPC_ADDR16_LO"},
    {5,   "PPC_ADDR16_HI"},
    {6,   "PPC_ADDR16_HA"},
    {7,   "PPC_ADDR14"},
    {8,   "PPC_ADDR14_BRTAKEN"},
    {9,   "PPC_ADDR14_BRNTAKEN"},
    {10,  "PPC_REL24"},
    {11,  "PPC_REL14"},
    {12,  "PPC_REL14_BRTAKEN"},
    {13,  "PPC_REL14_BRNTAKEN"},
    {14,  "PPC_GOT16"},
    {15,  "PPC_GOT16_LO"},
    {16,  "PPC_GOT16_HI"},
    {17,  "PPC_GOT16_HA"},
    {18,  "PPC_PLTREL24"},
    {19,  "PPC_COPY"},
    {20,  "PPC_GLOB_DAT"},
    {21,  "PPC_JMP_SLOT"},
    {22,  "PPC_RELATIVE"},
    {23,  "PPC_LOCAL24PC"},
    {24,  "PPC_UADDR32"},
    {25,  "PPC_UADDR16"},
    {26,  "PPC_REL32"},
    {27,  "PPC_PLT32"},
    {28,  "PPC_PLTREL32"},
    {29,  "PPC_PLT16_LO"},
    {30,  "PPC_PLT16_HI"},
    {31,  "PPC_PLT16_HA"},
    {32,  "PPC_SDAREL16"},
    {33,  "PPC_SECTOFF"},
    {34,  "PPC_SECTOFF_LO"},
    {35,  "PPC_SECTOFF_HI"},
    {36,  "PPC_SECTOFF_HA"},
    {67,  "PPC_TLS"},
    {68,  "PPC_DTPMOD32"},
    {69,  "PPC_TPREL16"},
    {70,  "PPC_TPREL16_LO"},
    {71,  "PPC_TPREL16_HI"},
    {72,  "PPC_TPREL16_HA"},
    {73,  "PPC_TPREL32"},
    {74,  "PPC_DTPREL16"},
    {75,  "PPC_DTPREL16_LO"},
    {76,  "PPC_DTPREL16_HI"},
    {77,  "PPC_DTPREL16_HA"},
    {78,  "PPC_DTPREL32"},
    {248, "PPC_IRELATIVE"},
    {249, "PPC_REL16"},
    {250, "PPC_REL16_LO"},
    {251, "PPC_REL16_HI"},
    {252, "PPC_REL16_HA"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_PPC64[] = {
    {0,   "PPC64_NONE"},
    {1,   "PPC64_ADDR32"},
    {2,   "PPC64_ADDR24"},
    {3,   "PPC64_ADDR16"},
    {4,   "PPC64_ADDR16_LO"},
    {5,   "PPC64_ADDR16_HI"},
    {6,   "PPC64_ADDR16_HA"},
    {7,   "PPC64_ADDR14"},
    {8,   "PPC64_ADDR14_BRTAKEN"},
    {9,   "PPC64_ADDR14_BRNTAKEN"},
    {10,  "PPC64_REL24"},
    {11,  "PPC64_REL14"},
    {12,  "PPC64_REL14_BRTAKEN"},
    {13,  "PPC64_REL14_BRNTAKEN"},
    {14,  "PPC64_GOT16"},
    {15,  "PPC64_GOT16_LO"},
    {16,  "PPC64_GOT16_HI"},
    {17,  "PPC64_GOT16_HA"},
    {19,  "PPC64_COPY"},
    {20,  "PPC64_GLOB_DAT"},
    {21,  "PPC64_JMP_SLOT"},
    {22,  "PPC64_RELATIVE"},
    {24,  "PPC64_UADDR32"},
    {25,  "PPC64_UADDR16"},
    {26,  "PPC64_REL32"},
    {27,  "PPC64_PLT32"},
    {28,  "PPC64_PLTREL32"},
    {29,  "PPC64_PLT16_LO"},
    {30,  "PPC64_PLT16_HI"},
    {31,  "PPC64_PLT16_HA"},
    {33,  "PPC64_SECTOFF"},
    {34,  "PPC64_SECTOFF_LO"},
    {35,  "PPC64_SECTOFF_HI"},
    {36,  "PPC64_SECTOFF_HA"},
    {37,  "PPC64_ADDR30"},
    {38,  "PPC64_ADDR64"},
    {39,  "PPC64_ADDR16_HIGHER"},
    {40,  "PPC64_ADDR16_HIGHERA"},
    {41,  "PPC64_ADDR16_HIGHEST"},
    {42,  "PPC64_ADDR16_HIGHESTA"},
    {43,  "PPC64_UADDR64"},
    {44,  "PPC64_REL64"},
    {45,  "PPC64_PLT64"},
    {46,  "PPC64_PLTREL64"},
    {47,  "PPC64_TOC16"},
    {48,  "PPC64_TOC16_LO"},
    {49,  "PPC64_TOC16_HI"},
    {50,  "PPC64_TOC16_HA"},
    {51,  "PPC64_TOC"},
    {63,  "PPC64_TOC16_DS"},
    {64,  "PPC64_TOC16_LO_DS"},
    {67,  "PPC64_TLS"},
    {68,  "PPC64_DTPMOD64"},
    {73,  "PPC64_TPREL64"},
    {78,  "PPC64_DTPREL64"},
    {248, "PPC64_IRELATIVE"},
    {249, "PPC64_REL16"},
    {250, "PPC64_REL16_LO"},
    {251, "PPC64_REL16_HI"},
    {252, "PPC64_REL16_HA"},
};

XBinary::XIDSTRING _TABLE_XELF_RelTypes_MIPS_Ext[] = {
    {60,  "MIPS_PC21_S2"},
    {61,  "MIPS_PC26_S2"},
    {62,  "MIPS_PC18_S3"},
    {63,  "MIPS_PC19_S2"},
    {64,  "MIPS_PCHI16"},
    {65,  "MIPS_PCLO16"},
    {248, "MIPS_PC32"},
    {249, "MIPS_EH"},
    {250, "MIPS_GNU_REL16_S2"},
    {253, "MIPS_GNU_VTINHERIT"},
    {254, "MIPS_GNU_VTENTRY"},
};
// clang-format on

static qint64 _xelfAlignUp(qint64 nValue, qint64 nAlign)
{
    return (nValue + (nAlign - 1)) & ~(nAlign - 1);
}

static qint64 _xelfTagOffset(XELF *pELF, XBinary::_MEMORY_MAP *pMemoryMap, QList<XELF::TAG_STRUCT> *pListTagStructs, qint64 nTag, bool bIs64)
{
    qint64 nResult = -1;

    QList<XELF::TAG_STRUCT> listTags = XELF::_getTagStructs(pListTagStructs, nTag);

    if (listTags.count()) {
        quint64 nAddress = bIs64 ? (quint64)listTags.at(0).nValue : (quint64)(quint32)listTags.at(0).nValue;
        nResult = pELF->addressToOffset(pMemoryMap, nAddress);
    }

    return nResult;
}

static qint64 _xelfTagValue(QList<XELF::TAG_STRUCT> *pListTagStructs, qint64 nTag, bool bIs64, qint64 nDefault)
{
    qint64 nResult = nDefault;

    QList<XELF::TAG_STRUCT> listTags = XELF::_getTagStructs(pListTagStructs, nTag);

    if (listTags.count()) {
        nResult = bIs64 ? listTags.at(0).nValue : (qint64)(quint32)listTags.at(0).nValue;
    }

    return nResult;
}

// Same result as XBinary::getStringFromIndex(nOffset, nSize, nIndex) when pbaTable holds the (offset, size) region
static QString _xelfStringFromTable(const QByteArray *pbaTable, quint32 nIndex)
{
    QString sResult;

    qint64 nTableSize = pbaTable->size();

    if ((qint64)nIndex < nTableSize) {
        qint64 nMaxSize = qMin(nTableSize - (qint64)nIndex, (qint64)0x10000);
        const char *pData = pbaTable->constData() + nIndex;
        qint32 nLen = 0;

        while ((nLen < nMaxSize) && (pData[nLen] != 0)) {
            nLen++;
        }

        sResult = QString::fromLatin1(pData, nLen);
    }

    return sResult;
}

// Read a string table once (bounded); empty when it does not fit the device
static QByteArray _xelfReadStringTable(XELF *pELF, qint64 nOffset, qint64 nSize)
{
    QByteArray baResult;

    if ((nOffset >= 0) && (nSize > 0) && (nSize <= 0x4000000) && pELF->checkOffsetSize(nOffset, nSize)) {
        baResult = pELF->read_array(nOffset, nSize);
    }

    return baResult;
}

static void _xelfInsertTable(QMap<quint64, QString> *pMap, XBinary::XIDSTRING *pTable, qint32 nCount, const QString &sPrefix)
{
    for (qint32 i = 0; i < nCount; i++) {
        if (sPrefix.isEmpty()) {
            pMap->insert(pTable[i].nID, pTable[i].sString);
        } else {
            pMap->insert(pTable[i].nID, sPrefix + "_" + pTable[i].sString);
        }
    }
}

static QMap<quint64, QString> _xelfRelTypes(quint16 nMachine, const QString &sPrefix)
{
    QMap<quint64, QString> mapResult;

    if (nMachine == XELF_DEF::S_EM_386) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_386_Full, sizeof(_TABLE_XELF_RelTypes_386_Full) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_X86_64) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_X86_64_Full, sizeof(_TABLE_XELF_RelTypes_X86_64_Full) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_ARM) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_ARM, sizeof(_TABLE_XELF_RelTypes_ARM) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_AARCH64) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_AARCH64, sizeof(_TABLE_XELF_RelTypes_AARCH64) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_RISCV) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_RISCV, sizeof(_TABLE_XELF_RelTypes_RISCV) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_PPC) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_PPC, sizeof(_TABLE_XELF_RelTypes_PPC) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_PPC64) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_PPC64, sizeof(_TABLE_XELF_RelTypes_PPC64) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if (nMachine == XELF_DEF::S_EM_MIPS) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_MIPS, sizeof(_TABLE_XELF_RelTypes_MIPS) / sizeof(XBinary::XIDSTRING), sPrefix);
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_MIPS_Ext, sizeof(_TABLE_XELF_RelTypes_MIPS_Ext) / sizeof(XBinary::XIDSTRING), sPrefix);
    } else if ((nMachine == XELF_DEF::S_EM_SPARC) || (nMachine == XELF_DEF::S_EM_SPARC32PLUS) || (nMachine == XELF_DEF::S_EM_SPARCV9)) {
        _xelfInsertTable(&mapResult, _TABLE_XELF_RelTypes_SPARC, sizeof(_TABLE_XELF_RelTypes_SPARC) / sizeof(XBinary::XIDSTRING), sPrefix);
    }

    return mapResult;
}

// Relocation type implied by RELR entries (the machine's RELATIVE type)
static quint32 _xelfRelativeType(quint16 nMachine)
{
    quint32 nResult = 0;

    if ((nMachine == XELF_DEF::S_EM_386) || (nMachine == XELF_DEF::S_EM_X86_64)) {
        nResult = 8;
    } else if (nMachine == XELF_DEF::S_EM_ARM) {
        nResult = 23;
    } else if (nMachine == XELF_DEF::S_EM_AARCH64) {
        nResult = 1027;
    } else if (nMachine == XELF_DEF::S_EM_RISCV) {
        nResult = 3;
    } else if ((nMachine == XELF_DEF::S_EM_PPC) || (nMachine == XELF_DEF::S_EM_PPC64) || (nMachine == XELF_DEF::S_EM_SPARC) ||
               (nMachine == XELF_DEF::S_EM_SPARC32PLUS) || (nMachine == XELF_DEF::S_EM_SPARCV9)) {
        nResult = 22;
    } else if (nMachine == XELF_DEF::S_EM_MIPS) {
        nResult = 3;
    }

    return nResult;
}

static const qint32 XELF_MAX_RECORDS = 0x100000;

// Read window over the device: tables with many small entries (relocations, symbols) are decoded from 256 KiB blocks
// instead of one device read per field. A range that is not wholly inside the device is not served (nullptr): the caller
// then falls back to the XBinary read_* functions, so results are identical either way.
struct _XELF_READ_CACHE {
    qint64 nStart;
    qint64 nTotalSize;  // -1: not known yet
    QByteArray baData;
};

static void _xelfCacheInit(_XELF_READ_CACHE *pCache)
{
    pCache->nStart = 0;
    pCache->nTotalSize = -1;
    pCache->baData.clear();
}

static const char *_xelfCachePtr(XELF *pELF, _XELF_READ_CACHE *pCache, qint64 nOffset, qint64 nSize)
{
    if ((nOffset < 0) || (nSize <= 0) || (nSize > 0x10000)) {
        return nullptr;
    }

    if ((pCache->baData.size() > 0) && (nOffset >= pCache->nStart) && ((nOffset + nSize) <= (pCache->nStart + pCache->baData.size()))) {
        return pCache->baData.constData() + (nOffset - pCache->nStart);
    }

    if (pCache->nTotalSize < 0) {
        pCache->nTotalSize = pELF->getSize();
    }

    if ((nOffset > pCache->nTotalSize) || (nSize > (pCache->nTotalSize - nOffset))) {
        return nullptr;
    }

    qint64 nChunkSize = qMin((qint64)0x40000, pCache->nTotalSize - nOffset);

    pCache->nStart = nOffset;
    pCache->baData = pELF->read_array(nOffset, nChunkSize);

    if (pCache->baData.size() < nSize) {
        pCache->baData.clear();

        return nullptr;
    }

    return pCache->baData.constData();
}

static quint64 _xelfCacheRead(XELF *pELF, _XELF_READ_CACHE *pCache, qint64 nOffset, qint32 nSize, bool bIsBigEndian)
{
    quint64 nResult = 0;

    const char *pData = _xelfCachePtr(pELF, pCache, nOffset, nSize);

    if (pData) {
        const uchar *pBytes = (const uchar *)pData;

        if (nSize == 1) {
            nResult = pBytes[0];
        } else if (nSize == 2) {
            nResult = bIsBigEndian ? qFromBigEndian<quint16>(pBytes) : qFromLittleEndian<quint16>(pBytes);
        } else if (nSize == 4) {
            nResult = bIsBigEndian ? qFromBigEndian<quint32>(pBytes) : qFromLittleEndian<quint32>(pBytes);
        } else if (nSize == 8) {
            nResult = bIsBigEndian ? qFromBigEndian<quint64>(pBytes) : qFromLittleEndian<quint64>(pBytes);
        }
    } else {
        if (nSize == 1) {
            nResult = pELF->read_uint8(nOffset);
        } else if (nSize == 2) {
            nResult = pELF->read_uint16(nOffset, bIsBigEndian);
        } else if (nSize == 4) {
            nResult = pELF->read_uint32(nOffset, bIsBigEndian);
        } else if (nSize == 8) {
            nResult = pELF->read_uint64(nOffset, bIsBigEndian);
        }
    }

    return nResult;
}

struct _XELF_SYMTAB_CONTEXT {
    qint64 nOffset;
    qint64 nSize;  // bytes available, clamped to the device
    qint64 nEntrySize;
    qint64 nStringTableOffset;
    qint64 nStringTableSize;
    qint64 nXIndexOffset;  // SHT_SYMTAB_SHNDX of the table, -1: none
    qint64 nXIndexSize;
    QList<QString> listSectionNames;
    QByteArray baStringTable;  // cached copy of the string table region (empty: read on demand)
    _XELF_READ_CACHE *pCache;  // read window for the symbol table, may be nullptr
};

static QString _xelfGetSymbolName(XELF *pELF, const _XELF_SYMTAB_CONTEXT &context, quint32 nIndex, bool bIs64, bool bIsBigEndian)
{
    QString sResult;

    if ((context.nOffset >= 0) && (context.nEntrySize > 0)) {
        qint64 nRelOffset = (qint64)nIndex * context.nEntrySize;

        if ((nRelOffset + context.nEntrySize) <= context.nSize) {
            qint64 nEntryOffset = context.nOffset + nRelOffset;
            quint32 nName = 0;
            quint8 nInfo = 0;
            quint32 nShndx = 0;
            _XELF_READ_CACHE localCache;
            _xelfCacheInit(&localCache);
            _XELF_READ_CACHE *pCache = context.pCache ? context.pCache : &localCache;

            nName = (quint32)_xelfCacheRead(pELF, pCache, nEntryOffset, 4, bIsBigEndian);

            if (bIs64) {
                nInfo = (quint8)_xelfCacheRead(pELF, pCache, nEntryOffset + 4, 1, bIsBigEndian);
                nShndx = (quint16)_xelfCacheRead(pELF, pCache, nEntryOffset + 6, 2, bIsBigEndian);
            } else {
                nInfo = (quint8)_xelfCacheRead(pELF, pCache, nEntryOffset + 12, 1, bIsBigEndian);
                nShndx = (quint16)_xelfCacheRead(pELF, pCache, nEntryOffset + 14, 2, bIsBigEndian);
            }

            if (nShndx == XELF_DEF::S_SHN_XINDEX) {
                // Section symbol of a section with index >= SHN_LORESERVE: the real index is in SHT_SYMTAB_SHNDX
                nShndx = 0xFFFFFFFF;

                if ((context.nXIndexOffset >= 0) && (((qint64)nIndex * 4 + 4) <= context.nXIndexSize)) {
                    nShndx = pELF->read_uint32(context.nXIndexOffset + (qint64)nIndex * 4, bIsBigEndian);
                }
            }

            if ((nName != 0) && (nName < 0x7FFFFFFF) && (context.nStringTableOffset >= 0)) {
                if (context.baStringTable.size() && (context.baStringTable.size() == context.nStringTableSize)) {
                    sResult = _xelfStringFromTable(&context.baStringTable, nName);
                } else {
                    sResult = pELF->getStringFromIndex(context.nStringTableOffset, context.nStringTableSize, (qint32)nName);
                }
            }

            if (sResult.isEmpty() && ((nInfo & 0x0F) == 3) && (nShndx < (quint32)context.listSectionNames.count())) {
                sResult = context.listSectionNames.at(nShndx);
            }
        }
    }

    return sResult;
}

static void _xelfReadRelocEntry(XELF *pELF, _XELF_READ_CACHE *pCache, qint64 nOffset, bool bIs64, bool bIsBigEndian, bool bIsRela, bool bIsMIPS64,
                                XELF::RELOC_RECORD *pRecord)
{
    if (bIs64) {
        pRecord->nAddress = _xelfCacheRead(pELF, pCache, nOffset, 8, bIsBigEndian);
        pRecord->nInfo = _xelfCacheRead(pELF, pCache, nOffset + 8, 8, bIsBigEndian);

        if (bIsMIPS64) {
            // MIPS64: r_sym (32), r_ssym (8), r_type3 (8), r_type2 (8), r_type (8), byte order independent of the word
            pRecord->nSymbol = (quint32)_xelfCacheRead(pELF, pCache, nOffset + 8, 4, bIsBigEndian);
            quint8 nType3 = (quint8)_xelfCacheRead(pELF, pCache, nOffset + 13, 1, bIsBigEndian);
            quint8 nType2 = (quint8)_xelfCacheRead(pELF, pCache, nOffset + 14, 1, bIsBigEndian);
            quint8 nType1 = (quint8)_xelfCacheRead(pELF, pCache, nOffset + 15, 1, bIsBigEndian);
            pRecord->nType = (quint32)nType1 | ((quint32)nType2 << 8) | ((quint32)nType3 << 16);
        } else {
            pRecord->nSymbol = (quint32)(pRecord->nInfo >> 32);
            pRecord->nType = (quint32)(pRecord->nInfo & 0xFFFFFFFF);
        }

        if (bIsRela) {
            pRecord->nAddend = (qint64)_xelfCacheRead(pELF, pCache, nOffset + 16, 8, bIsBigEndian);
        }
    } else {
        pRecord->nAddress = _xelfCacheRead(pELF, pCache, nOffset, 4, bIsBigEndian);
        pRecord->nInfo = _xelfCacheRead(pELF, pCache, nOffset + 4, 4, bIsBigEndian);
        pRecord->nSymbol = (quint32)(pRecord->nInfo >> 8);
        pRecord->nType = (quint32)(pRecord->nInfo & 0xFF);

        if (bIsRela) {
            pRecord->nAddend = (qint32)(quint32)_xelfCacheRead(pELF, pCache, nOffset + 8, 4, bIsBigEndian);
        }
    }
}

static void _xelfExpandRelr(XELF *pELF, qint64 nOffset, qint64 nSize, bool bIs64, bool bIsBigEndian, XBinary::PDSTRUCT *pPdStruct, qint32 nLimit,
                            QList<XADDR> *pListAddresses, QList<qint64> *pListWordOffsets)
{
    qint64 nWordSize = bIs64 ? 8 : 4;
    qint64 nNumberOfWords = nSize / nWordSize;
    quint64 nBase = 0;
    qint32 nBitsPerWord = (qint32)(nWordSize * 8 - 1);

    for (qint64 i = 0; (i < nNumberOfWords) && XBinary::isPdStructNotCanceled(pPdStruct); i++) {
        qint64 nWordOffset = nOffset + i * nWordSize;
        quint64 nWord = bIs64 ? pELF->read_uint64(nWordOffset, bIsBigEndian) : (quint64)pELF->read_uint32(nWordOffset, bIsBigEndian);

        if ((nWord & 1) == 0) {
            if (pListAddresses->count() >= nLimit) {
                break;
            }

            pListAddresses->append(nWord);
            pListWordOffsets->append(nWordOffset);
            nBase = nWord + nWordSize;
        } else {
            quint64 nBitmap = nWord >> 1;

            for (qint32 j = 0; (j < nBitsPerWord) && (nBitmap != 0); j++) {
                if (nBitmap & 1) {
                    if (pListAddresses->count() >= nLimit) {
                        break;
                    }

                    pListAddresses->append(nBase + (quint64)j * nWordSize);
                    pListWordOffsets->append(nWordOffset);
                }

                nBitmap >>= 1;
            }

            nBase += (quint64)nBitsPerWord * nWordSize;
        }

        if (pListAddresses->count() >= nLimit) {
            break;
        }
    }
}

QList<XELF::NOTE_RECORD> XELF::getNoteRecords(bool bSegments, bool bSections, PDSTRUCT *pPdStruct)
{
    QList<XELF_DEF::Elf_Phdr> listProgramHeaders;
    QList<XELF_DEF::Elf_Shdr> listSectionHeaders;

    if (bSegments) {
        listProgramHeaders = getElf_PhdrList(-1);
    }

    if (bSections) {
        listSectionHeaders = getElf_ShdrList(-1);
    }

    return getNoteRecords(&listProgramHeaders, &listSectionHeaders, pPdStruct);
}

QList<XELF::NOTE_RECORD> XELF::getNoteRecords(QList<XELF_DEF::Elf_Phdr> *pListProgramHeaders, QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders, PDSTRUCT *pPdStruct)
{
    QList<NOTE_RECORD> listResult;
    QSet<qint64> stOffsets;

    bool bIsBigEndian = isBigEndian();
    qint64 nTotalSize = getSize();

    for (qint32 nPass = 0; nPass < 2; nPass++) {
        qint32 nNumberOfHeaders = 0;

        if ((nPass == 0) && pListProgramHeaders) {
            nNumberOfHeaders = pListProgramHeaders->count();
        } else if ((nPass == 1) && pListSectionHeaders) {
            nNumberOfHeaders = pListSectionHeaders->count();
        }

        for (qint32 i = 0; (i < nNumberOfHeaders) && isPdStructNotCanceled(pPdStruct); i++) {
            qint64 nOffset = 0;
            qint64 nSize = 0;
            quint32 nAlign = 4;
            bool bIsNote = false;

            if (nPass == 0) {
                const XELF_DEF::Elf_Phdr &phdr = pListProgramHeaders->at(i);

                if (phdr.p_type == XELF_DEF::S_PT_NOTE) {
                    bIsNote = true;
                    nOffset = (qint64)phdr.p_offset;
                    nSize = _xelfClampSize(nOffset, (qint64)phdr.p_filesz, nTotalSize);
                    nAlign = (phdr.p_align == 8) ? 8 : 4;
                }
            } else {
                const XELF_DEF::Elf_Shdr &shdr = pListSectionHeaders->at(i);

                if (shdr.sh_type == XELF_DEF::S_SHT_NOTE) {
                    bIsNote = true;
                    nOffset = (qint64)shdr.sh_offset;
                    nSize = _xelfClampSize(nOffset, (qint64)shdr.sh_size, nTotalSize);
                    nAlign = (shdr.sh_addralign == 8) ? 8 : 4;
                }
            }

            if (bIsNote && (nSize > 0)) {
                QList<NOTE_RECORD> listNotes = _getNoteRecords(nOffset, nSize, nAlign, bIsBigEndian, pPdStruct);
                qint32 nNumberOfNotes = listNotes.count();

                for (qint32 j = 0; j < nNumberOfNotes; j++) {
                    NOTE_RECORD record = listNotes.at(j);

                    if (!stOffsets.contains(record.nOffset)) {
                        record.bIsSection = (nPass == 1);
                        record.nSourceIndex = i;
                        stOffsets.insert(record.nOffset);
                        listResult.append(record);
                    }
                }
            }

            if (listResult.count() >= XELF_MAX_RECORDS) {
                break;
            }
        }
    }

    return listResult;
}

QList<XELF::NOTE_RECORD> XELF::_getNoteRecords(qint64 nOffset, qint64 nSize, quint32 nAlign, bool bIsBigEndian, PDSTRUCT *pPdStruct)
{
    QList<NOTE_RECORD> listResult;

    if (nAlign != 8) {
        nAlign = 4;
    }

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    while ((nSize >= 12) && isPdStructNotCanceled(pPdStruct) && (listResult.count() < 0x10000)) {
        quint32 nNameSize = read_uint32(nOffset + 0, bIsBigEndian);
        quint32 nDescSize = read_uint32(nOffset + 4, bIsBigEndian);
        quint32 nType = read_uint32(nOffset + 8, bIsBigEndian);

        qint64 nDescRelOffset = _xelfAlignUp(12 + (qint64)nNameSize, nAlign);
        qint64 nNoteSize = _xelfAlignUp(nDescRelOffset + (qint64)nDescSize, nAlign);

        if ((nDescRelOffset + (qint64)nDescSize) > nSize) {
            break;
        }

        NOTE_RECORD record = {};
        record.nOffset = nOffset;
        record.nSize = qMin(nNoteSize, nSize);
        record.nNameSize = nNameSize;
        record.nDescSize = nDescSize;
        record.nType = nType;
        record.nAlign = nAlign;
        record.nSourceIndex = -1;

        if (nNameSize >= 1) {
            record.sName = read_ansiString(nOffset + 12, nNameSize - 1);
        }

        record.nDataOffset = nOffset + nDescRelOffset;
        record.nDataSize = nDescSize;

        listResult.append(record);

        nOffset += record.nSize;
        nSize -= record.nSize;
    }

    return listResult;
}

XELF::NOTE_GNU_ABI_TAG XELF::_readNoteGnuAbiTag(const NOTE_RECORD &noteRecord)
{
    NOTE_GNU_ABI_TAG result = {};

    if ((noteRecord.sName == "GNU") && (noteRecord.nType == XELF_DEF::S_NT_GNU_ABI_TAG) && (noteRecord.nDataSize >= 16) && checkOffsetSize(noteRecord.nDataOffset, 16)) {
        bool bIsBigEndian = isBigEndian();

        result.nOS = read_uint32(noteRecord.nDataOffset + 0, bIsBigEndian);
        result.nMajor = read_uint32(noteRecord.nDataOffset + 4, bIsBigEndian);
        result.nMinor = read_uint32(noteRecord.nDataOffset + 8, bIsBigEndian);
        result.nSubMinor = read_uint32(noteRecord.nDataOffset + 12, bIsBigEndian);
        result.bIsValid = true;
    }

    return result;
}

XELF::NOTE_GNU_BUILD_ID XELF::_readNoteGnuBuildId(const NOTE_RECORD &noteRecord)
{
    NOTE_GNU_BUILD_ID result = {};

    if ((noteRecord.sName == "GNU") && (noteRecord.nType == XELF_DEF::S_NT_GNU_BUILD_ID) && (noteRecord.nDataSize > 0) && (noteRecord.nDataSize <= 0x1000) &&
        checkOffsetSize(noteRecord.nDataOffset, noteRecord.nDataSize)) {
        result.baBuildId = read_array(noteRecord.nDataOffset, noteRecord.nDataSize);
        result.sBuildId = QString::fromLatin1(result.baBuildId.toHex());
        result.bIsValid = (result.baBuildId.size() == noteRecord.nDataSize);
    }

    return result;
}

QList<XELF::NOTE_GNU_PROPERTY> XELF::_readNoteGnuProperties(const NOTE_RECORD &noteRecord, PDSTRUCT *pPdStruct)
{
    QList<NOTE_GNU_PROPERTY> listResult;

    if ((noteRecord.sName == "GNU") && (noteRecord.nType == XELF_DEF::S_NT_GNU_PROPERTY_TYPE_0) && (noteRecord.nDataSize > 0) &&
        checkOffsetSize(noteRecord.nDataOffset, noteRecord.nDataSize)) {
        bool bIsBigEndian = isBigEndian();
        qint64 nAlign = is64() ? 8 : 4;
        qint64 nPos = 0;

        while (((nPos + 8) <= noteRecord.nDataSize) && isPdStructNotCanceled(pPdStruct) && (listResult.count() < 0x1000)) {
            NOTE_GNU_PROPERTY record = {};
            record.nOffset = noteRecord.nDataOffset + nPos;
            record.nType = read_uint32(record.nOffset, bIsBigEndian);
            record.nDataSize = read_uint32(record.nOffset + 4, bIsBigEndian);
            record.nDataOffset = record.nOffset + 8;

            if ((nPos + 8 + (qint64)record.nDataSize) > noteRecord.nDataSize) {
                break;
            }

            if (record.nDataSize == 4) {
                record.nValue = read_uint32(record.nDataOffset, bIsBigEndian);
            } else if (record.nDataSize == 8) {
                record.nValue = read_uint64(record.nDataOffset, bIsBigEndian);
            }

            listResult.append(record);

            nPos = _xelfAlignUp(nPos + 8 + (qint64)record.nDataSize, nAlign);
        }
    }

    return listResult;
}

XELF::NOTE_PRSTATUS XELF::_readNotePrStatus(const NOTE_RECORD &noteRecord)
{
    NOTE_PRSTATUS result = {};
    result.nFpValid = -1;

    if ((noteRecord.sName == "CORE") && (noteRecord.nType == XELF_DEF::S_NT_PRSTATUS) && checkOffsetSize(noteRecord.nDataOffset, noteRecord.nDataSize)) {
        bool bIsBigEndian = isBigEndian();
        bool bIs64 = is64();
        qint64 nWordSize = bIs64 ? 8 : 4;
        // struct elf_prstatus: elf_siginfo (12), short pr_cursig, long pr_sigpend, long pr_sighold, 4 x pid_t, 4 x timeval, pr_reg, int pr_fpvalid
        qint64 nSigPendOffset = 16;
        qint64 nPidOffset = nSigPendOffset + 2 * nWordSize;
        qint64 nTimesOffset = nPidOffset + 16;
        qint64 nRegOffset = nTimesOffset + 8 * nWordSize;

        if (noteRecord.nDataSize >= nRegOffset) {
            qint64 nBase = noteRecord.nDataOffset;

            result.nSigNo = read_int32(nBase + 0, bIsBigEndian);
            result.nSigCode = read_int32(nBase + 4, bIsBigEndian);
            result.nSigErrno = read_int32(nBase + 8, bIsBigEndian);
            result.nCurSig = read_uint16(nBase + 12, bIsBigEndian);

            if (bIs64) {
                result.nSigPend = read_uint64(nBase + nSigPendOffset, bIsBigEndian);
                result.nSigHold = read_uint64(nBase + nSigPendOffset + 8, bIsBigEndian);
            } else {
                result.nSigPend = read_uint32(nBase + nSigPendOffset, bIsBigEndian);
                result.nSigHold = read_uint32(nBase + nSigPendOffset + 4, bIsBigEndian);
            }

            result.nPid = read_uint32(nBase + nPidOffset + 0, bIsBigEndian);
            result.nPPid = read_uint32(nBase + nPidOffset + 4, bIsBigEndian);
            result.nPGrp = read_uint32(nBase + nPidOffset + 8, bIsBigEndian);
            result.nSid = read_uint32(nBase + nPidOffset + 12, bIsBigEndian);

            quint64 nTimes[8] = {};

            for (qint32 i = 0; i < 8; i++) {
                qint64 nTimeOffset = nBase + nTimesOffset + i * nWordSize;
                nTimes[i] = bIs64 ? read_uint64(nTimeOffset, bIsBigEndian) : (quint64)read_uint32(nTimeOffset, bIsBigEndian);
            }

            result.nUTimeSec = nTimes[0];
            result.nUTimeUSec = nTimes[1];
            result.nSTimeSec = nTimes[2];
            result.nSTimeUSec = nTimes[3];
            result.nCUTimeSec = nTimes[4];
            result.nCUTimeUSec = nTimes[5];
            result.nCSTimeSec = nTimes[6];
            result.nCSTimeUSec = nTimes[7];

            result.nRegOffset = nBase + nRegOffset;

            qint64 nRegSize = noteRecord.nDataSize - nRegOffset - 4;

            if (nRegSize > 0) {
                result.nRegSize = nRegSize - (nRegSize % nWordSize);
                result.nFpValid = read_int32(result.nRegOffset + result.nRegSize, bIsBigEndian);
            }

            result.bIsValid = true;
        }
    }

    return result;
}

XELF::NOTE_PRPSINFO XELF::_readNotePrPsInfo(const NOTE_RECORD &noteRecord)
{
    NOTE_PRPSINFO result = {};

    if ((noteRecord.sName == "CORE") && (noteRecord.nType == XELF_DEF::S_NT_PRPSINFO) && checkOffsetSize(noteRecord.nDataOffset, noteRecord.nDataSize)) {
        bool bIsBigEndian = isBigEndian();
        bool bIs64 = is64();
        qint64 nBase = noteRecord.nDataOffset;
        qint64 nIdsOffset = 0;
        qint64 nNamesOffset = 0;
        bool bUid16 = false;
        qint64 nNeeded = 0;

        // struct elf_prpsinfo: 4 x char, long pr_flag, uid, gid, 4 x pid_t, char pr_fname[16], char pr_psargs[80]
        if (bIs64) {
            nIdsOffset = 16;
            nNeeded = 136;
        } else if (noteRecord.nDataSize >= 128) {
            nIdsOffset = 8;
            nNeeded = 128;
        } else {
            nIdsOffset = 8;  // 16-bit uid/gid (i386, ARM)
            nNeeded = 124;
            bUid16 = true;
        }

        if (noteRecord.nDataSize >= nNeeded) {
            result.nState = read_uint8(nBase + 0);
            result.nSName = read_uint8(nBase + 1);
            result.nZomb = read_uint8(nBase + 2);
            result.nNice = (qint8)read_uint8(nBase + 3);

            if (bIs64) {
                result.nFlag = read_uint64(nBase + 8, bIsBigEndian);
            } else {
                result.nFlag = read_uint32(nBase + 4, bIsBigEndian);
            }

            qint64 nPidOffset = 0;

            if (bUid16) {
                result.nUid = read_uint16(nBase + nIdsOffset, bIsBigEndian);
                result.nGid = read_uint16(nBase + nIdsOffset + 2, bIsBigEndian);
                nPidOffset = nIdsOffset + 4;
            } else {
                result.nUid = read_uint32(nBase + nIdsOffset, bIsBigEndian);
                result.nGid = read_uint32(nBase + nIdsOffset + 4, bIsBigEndian);
                nPidOffset = nIdsOffset + 8;
            }

            result.nPid = read_uint32(nBase + nPidOffset + 0, bIsBigEndian);
            result.nPPid = read_uint32(nBase + nPidOffset + 4, bIsBigEndian);
            result.nPGrp = read_uint32(nBase + nPidOffset + 8, bIsBigEndian);
            result.nSid = read_uint32(nBase + nPidOffset + 12, bIsBigEndian);

            nNamesOffset = nPidOffset + 16;

            result.sFileName = read_ansiString(nBase + nNamesOffset, 16);
            result.sPsArgs = read_ansiString(nBase + nNamesOffset + 16, 80);
            result.bIsValid = true;
        }
    }

    return result;
}

QList<XELF::NOTE_AUXV_RECORD> XELF::_readNoteAuxv(const NOTE_RECORD &noteRecord, PDSTRUCT *pPdStruct)
{
    QList<NOTE_AUXV_RECORD> listResult;

    if ((noteRecord.sName == "CORE") && (noteRecord.nType == XELF_DEF::S_NT_AUXV) && checkOffsetSize(noteRecord.nDataOffset, noteRecord.nDataSize)) {
        bool bIsBigEndian = isBigEndian();
        bool bIs64 = is64();
        qint64 nWordSize = bIs64 ? 8 : 4;
        qint64 nNumberOfRecords = qMin(noteRecord.nDataSize / (2 * nWordSize), (qint64)0x10000);

        for (qint64 i = 0; (i < nNumberOfRecords) && isPdStructNotCanceled(pPdStruct); i++) {
            NOTE_AUXV_RECORD record = {};
            record.nOffset = noteRecord.nDataOffset + i * 2 * nWordSize;

            if (bIs64) {
                record.nType = read_uint64(record.nOffset, bIsBigEndian);
                record.nValue = read_uint64(record.nOffset + 8, bIsBigEndian);
            } else {
                record.nType = read_uint32(record.nOffset, bIsBigEndian);
                record.nValue = read_uint32(record.nOffset + 4, bIsBigEndian);
            }

            listResult.append(record);

            if (record.nType == 0) {  // AT_NULL
                break;
            }
        }
    }

    return listResult;
}

XELF::NOTE_FILE XELF::_readNoteFile(const NOTE_RECORD &noteRecord, PDSTRUCT *pPdStruct)
{
    NOTE_FILE result = {};

    if ((noteRecord.sName == "CORE") && (noteRecord.nType == XELF_DEF::S_NT_FILE) && checkOffsetSize(noteRecord.nDataOffset, noteRecord.nDataSize)) {
        bool bIsBigEndian = isBigEndian();
        bool bIs64 = is64();
        qint64 nWordSize = bIs64 ? 8 : 4;

        if (noteRecord.nDataSize >= 2 * nWordSize) {
            qint64 nBase = noteRecord.nDataOffset;

            if (bIs64) {
                result.nCount = read_uint64(nBase, bIsBigEndian);
                result.nPageSize = read_uint64(nBase + 8, bIsBigEndian);
            } else {
                result.nCount = read_uint32(nBase, bIsBigEndian);
                result.nPageSize = read_uint32(nBase + 4, bIsBigEndian);
            }

            qint64 nMaxCount = (noteRecord.nDataSize - 2 * nWordSize) / (3 * nWordSize);

            if ((result.nCount <= (quint64)nMaxCount) && (result.nCount <= 0x100000)) {
                qint64 nTableOffset = nBase + 2 * nWordSize;
                qint64 nNamesOffset = nTableOffset + (qint64)result.nCount * 3 * nWordSize;
                qint64 nNamesSize = (nBase + noteRecord.nDataSize) - nNamesOffset;
                QByteArray baNames = read_array(nNamesOffset, nNamesSize);
                qint32 nNamePos = 0;

                for (quint64 i = 0; (i < result.nCount) && isPdStructNotCanceled(pPdStruct); i++) {
                    NOTE_FILE_RECORD record = {};
                    qint64 nRecordOffset = nTableOffset + (qint64)i * 3 * nWordSize;

                    if (bIs64) {
                        record.nStart = read_uint64(nRecordOffset, bIsBigEndian);
                        record.nEnd = read_uint64(nRecordOffset + 8, bIsBigEndian);
                        record.nFileOffset = read_uint64(nRecordOffset + 16, bIsBigEndian);
                    } else {
                        record.nStart = read_uint32(nRecordOffset, bIsBigEndian);
                        record.nEnd = read_uint32(nRecordOffset + 4, bIsBigEndian);
                        record.nFileOffset = read_uint32(nRecordOffset + 8, bIsBigEndian);
                    }

                    if (nNamePos < baNames.size()) {
                        qint32 nEnd = baNames.indexOf('\0', nNamePos);

                        if (nEnd == -1) {
                            nEnd = baNames.size();
                        }

                        record.sFileName = QString::fromUtf8(baNames.constData() + nNamePos, nEnd - nNamePos);
                        nNamePos = nEnd + 1;
                    }

                    result.listRecords.append(record);
                }

                result.bIsValid = true;
            }
        }
    }

    return result;
}

QMap<quint64, QString> XELF::getNoteTypesGNUS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_NoteTypes_GNU, sizeof(_TABLE_XELF_NoteTypes_GNU) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getNoteTypesCoreS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_NoteTypes_Core, sizeof(_TABLE_XELF_NoteTypes_Core) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XELF::getGnuPropertyTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_GnuPropertyTypes, sizeof(_TABLE_XELF_GnuPropertyTypes) / sizeof(XBinary::XIDSTRING));
}

QList<XELF::RELOC_RECORD> XELF::getRelocRecords(PDSTRUCT *pPdStruct)
{
    QList<RELOC_RECORD> listResult;

    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(-1);

    bool bSections = false;

    qint32 nNumberOfSections = listSectionHeaders.count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        quint32 nType = listSectionHeaders.at(i).sh_type;

        if ((nType == XELF_DEF::S_SHT_REL) || (nType == XELF_DEF::S_SHT_RELA) || (nType == XELF_DEF::S_SHT_RELR) || (nType == XELF_DEF::S_SHT_ANDROID_RELR)) {
            bSections = true;
            break;
        }
    }

    if (bSections) {
        listResult = getRelocRecordsFromSections(&listSectionHeaders, pPdStruct);
    } else {
        _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);
        QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(-1);
        QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

        listResult = getRelocRecordsFromDynamic(&memoryMap, &listTagStructs, pPdStruct);
    }

    return listResult;
}

QList<XELF::RELOC_RECORD> XELF::getRelocRecordsFromSections(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders, PDSTRUCT *pPdStruct)
{
    QList<RELOC_RECORD> listResult;

    if (!pListSectionHeaders) {
        return listResult;
    }

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();
    quint16 nMachine = getHdr().e_machine;
    bool bIsMIPS64 = bIs64 && (nMachine == XELF_DEF::S_EM_MIPS);
    qint64 nTotalSize = getSize();
    QMap<quint64, QString> mapTypes = _xelfRelTypes(nMachine, PREFIX_R);

    QByteArray baStringTable = getSection(getSectionStringTable());
    QList<SECTION_RECORD> listSectionRecords = getSectionRecords(pListSectionHeaders, isImage(), &baStringTable);
    QList<QString> listSectionNames;

    for (qint32 i = 0; i < listSectionRecords.count(); i++) {
        listSectionNames.append(listSectionRecords.at(i).sName);
    }

    qint32 nNumberOfSections = pListSectionHeaders->count();
    qint32 nCachedStringSection = -1;  // relocatable objects have many REL sections sharing one string table: read it once
    QByteArray baCachedStringTable;
    qint32 nCachedXIndexSymtab = -1;
    qint64 nCachedXIndexOffset = -1;
    qint64 nCachedXIndexSize = 0;
    _XELF_READ_CACHE relocCache;
    _XELF_READ_CACHE symbolCache;
    _xelfCacheInit(&relocCache);
    _xelfCacheInit(&symbolCache);

    for (qint32 i = 0; (i < nNumberOfSections) && isPdStructNotCanceled(pPdStruct); i++) {
        const XELF_DEF::Elf_Shdr &shdr = pListSectionHeaders->at(i);

        bool bIsRel = (shdr.sh_type == XELF_DEF::S_SHT_REL);
        bool bIsRela = (shdr.sh_type == XELF_DEF::S_SHT_RELA);
        bool bIsRelr = (shdr.sh_type == XELF_DEF::S_SHT_RELR) || (shdr.sh_type == XELF_DEF::S_SHT_ANDROID_RELR);

        if (!(bIsRel || bIsRela || bIsRelr)) {
            continue;
        }

        qint64 nOffset = (qint64)shdr.sh_offset;
        qint64 nSize = _xelfClampSize(nOffset, (qint64)shdr.sh_size, nTotalSize);

        qint32 nTargetSection = -1;
        QString sTargetSectionName;

        if ((shdr.sh_info != 0) && (shdr.sh_info < (quint32)nNumberOfSections)) {
            nTargetSection = (qint32)shdr.sh_info;

            if (nTargetSection < listSectionNames.count()) {
                sTargetSectionName = listSectionNames.at(nTargetSection);
            }
        }

        if (bIsRelr) {
            QList<XADDR> listAddresses;
            QList<qint64> listWordOffsets;

            _xelfExpandRelr(this, nOffset, nSize, bIs64, bIsBigEndian, pPdStruct, XELF_MAX_RECORDS - listResult.count(), &listAddresses, &listWordOffsets);

            quint32 nRelativeType = _xelfRelativeType(nMachine);
            qint32 nNumberOfAddresses = listAddresses.count();

            for (qint32 j = 0; j < nNumberOfAddresses; j++) {
                RELOC_RECORD record = {};
                record.nOffset = listWordOffsets.at(j);
                record.nSource = RELOC_SOURCE_SECTION;
                record.nTableIndex = i;
                record.bIsRelr = true;
                record.nAddress = listAddresses.at(j);
                record.nType = nRelativeType;
                record.sTypeName = mapTypes.value(nRelativeType);
                record.nTargetSection = nTargetSection;
                record.sTargetSectionName = sTargetSectionName;

                listResult.append(record);
            }
        } else {
            qint64 nEntrySize = 0;

            if (bIs64) {
                nEntrySize = bIsRela ? 24 : 16;
            } else {
                nEntrySize = bIsRela ? 12 : 8;
            }

            _XELF_SYMTAB_CONTEXT context = {};
            context.nOffset = -1;
            context.nStringTableOffset = -1;
            context.nXIndexOffset = -1;
            context.listSectionNames = listSectionNames;
            context.pCache = &symbolCache;

            if (shdr.sh_link < (quint32)nNumberOfSections) {
                const XELF_DEF::Elf_Shdr &symShdr = pListSectionHeaders->at((qint32)shdr.sh_link);

                if ((symShdr.sh_type == XELF_DEF::S_SHT_SYMTAB) || (symShdr.sh_type == XELF_DEF::S_SHT_DYNSYM)) {
                    if (nCachedXIndexSymtab != (qint32)shdr.sh_link) {
                        nCachedXIndexSymtab = (qint32)shdr.sh_link;
                        nCachedXIndexOffset = -1;
                        nCachedXIndexSize = 0;

                        for (qint32 k = 0; k < nNumberOfSections; k++) {
                            const XELF_DEF::Elf_Shdr &xShdr = pListSectionHeaders->at(k);

                            if ((xShdr.sh_type == XELF_DEF::S_SHT_SYMTAB_SHNDX) && (xShdr.sh_link == shdr.sh_link)) {
                                nCachedXIndexOffset = (qint64)xShdr.sh_offset;
                                nCachedXIndexSize = _xelfClampSize(nCachedXIndexOffset, (qint64)xShdr.sh_size, nTotalSize);
                                break;
                            }
                        }
                    }

                    context.nXIndexOffset = nCachedXIndexOffset;
                    context.nXIndexSize = nCachedXIndexSize;

                    context.nOffset = (qint64)symShdr.sh_offset;
                    context.nSize = _xelfClampSize(context.nOffset, (qint64)symShdr.sh_size, nTotalSize);
                    context.nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);

                    if (symShdr.sh_link < (quint32)nNumberOfSections) {
                        const XELF_DEF::Elf_Shdr &strShdr = pListSectionHeaders->at((qint32)symShdr.sh_link);
                        context.nStringTableOffset = (qint64)strShdr.sh_offset;
                        context.nStringTableSize = _xelfClampSize(context.nStringTableOffset, (qint64)strShdr.sh_size, nTotalSize);
                        if (nCachedStringSection != (qint32)symShdr.sh_link) {
                            nCachedStringSection = (qint32)symShdr.sh_link;
                            baCachedStringTable = _xelfReadStringTable(this, context.nStringTableOffset, context.nStringTableSize);
                        }

                        context.baStringTable = baCachedStringTable;
                    }
                }
            }

            qint64 nNumberOfEntries = nSize / nEntrySize;

            for (qint64 j = 0; (j < nNumberOfEntries) && (listResult.count() < XELF_MAX_RECORDS) && isPdStructNotCanceled(pPdStruct); j++) {
                RELOC_RECORD record = {};
                record.nOffset = nOffset + j * nEntrySize;
                record.nSource = RELOC_SOURCE_SECTION;
                record.nTableIndex = i;
                record.bIsRela = bIsRela;
                record.nTargetSection = nTargetSection;
                record.sTargetSectionName = sTargetSectionName;

                _xelfReadRelocEntry(this, &relocCache, record.nOffset, bIs64, bIsBigEndian, bIsRela, bIsMIPS64, &record);

                record.sTypeName = mapTypes.value(bIsMIPS64 ? (record.nType & 0xFF) : record.nType);

                if (record.nSymbol != 0) {
                    record.sSymbolName = _xelfGetSymbolName(this, context, record.nSymbol, bIs64, bIsBigEndian);
                }

                listResult.append(record);
            }
        }

        if (listResult.count() >= XELF_MAX_RECORDS) {
            break;
        }
    }

    return listResult;
}

QList<XELF::RELOC_RECORD> XELF::getRelocRecordsFromDynamic(_MEMORY_MAP *pMemoryMap, QList<TAG_STRUCT> *pListTagStructs, PDSTRUCT *pPdStruct)
{
    QList<RELOC_RECORD> listResult;

    if ((!pMemoryMap) || (!pListTagStructs)) {
        return listResult;
    }

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();
    quint16 nMachine = getHdr().e_machine;
    bool bIsMIPS64 = bIs64 && (nMachine == XELF_DEF::S_EM_MIPS);
    qint64 nTotalSize = getSize();
    QMap<quint64, QString> mapTypes = _xelfRelTypes(nMachine, PREFIX_R);

    _XELF_READ_CACHE relocCache;
    _XELF_READ_CACHE symbolCache;
    _xelfCacheInit(&relocCache);
    _xelfCacheInit(&symbolCache);

    _XELF_SYMTAB_CONTEXT context = {};
    context.nOffset = -1;
    context.nStringTableOffset = -1;
    context.nXIndexOffset = -1;
    context.pCache = &symbolCache;

    context.nOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_SYMTAB, bIs64);

    if (context.nOffset >= 0) {
        context.nSize = _xelfClampSize(context.nOffset, nTotalSize, nTotalSize);
        context.nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);
    }

    if (_getTagStructs(pListTagStructs, XELF_DEF::S_DT_STRSZ).count()) {
        context.nStringTableOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_STRTAB, bIs64);
        context.nStringTableSize = _xelfClampSize(context.nStringTableOffset, _xelfTagValue(pListTagStructs, XELF_DEF::S_DT_STRSZ, bIs64, 0), nTotalSize);
        context.baStringTable = _xelfReadStringTable(this, context.nStringTableOffset, context.nStringTableSize);
    }

    QSet<qint64> stOffsets;

    // RELA, REL, JMPREL (REL or RELA by DT_PLTREL), RELR
    for (qint32 nPass = 0; (nPass < 4) && isPdStructNotCanceled(pPdStruct); nPass++) {
        qint64 nTagAddress = 0;
        qint64 nTagSize = 0;
        quint32 nSource = RELOC_SOURCE_UNKNOWN;
        bool bIsRela = false;
        bool bIsRelr = false;
        bool bPresent = false;

        if (nPass == 0) {
            QList<TAG_STRUCT> listTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELA);
            QList<TAG_STRUCT> listSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELASZ);

            if (listTab.count() && listSize.count()) {
                bPresent = true;
                nTagAddress = listTab.at(0).nValue;
                nTagSize = listSize.at(0).nValue;
                nSource = RELOC_SOURCE_DT_RELA;
                bIsRela = true;
            }
        } else if (nPass == 1) {
            QList<TAG_STRUCT> listTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_REL);
            QList<TAG_STRUCT> listSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELSZ);

            if (listTab.count() && listSize.count()) {
                bPresent = true;
                nTagAddress = listTab.at(0).nValue;
                nTagSize = listSize.at(0).nValue;
                nSource = RELOC_SOURCE_DT_REL;
            }
        } else if (nPass == 2) {
            QList<TAG_STRUCT> listTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_JMPREL);
            QList<TAG_STRUCT> listSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_PLTRELSZ);
            QList<TAG_STRUCT> listPltRel = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_PLTREL);

            if (listTab.count() && listSize.count()) {
                bPresent = true;
                nTagAddress = listTab.at(0).nValue;
                nTagSize = listSize.at(0).nValue;
                nSource = RELOC_SOURCE_DT_JMPREL;

                if (listPltRel.count()) {
                    bIsRela = (listPltRel.at(0).nValue == XELF_DEF::S_DT_RELA);
                } else {
                    bIsRela = (_getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELA).count() > 0);
                }
            }
        } else if (nPass == 3) {
            QList<TAG_STRUCT> listTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELR);
            QList<TAG_STRUCT> listSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_RELRSZ);

            if (listTab.isEmpty() || listSize.isEmpty()) {
                listTab = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_ANDROID_RELR);
                listSize = _getTagStructs(pListTagStructs, XELF_DEF::S_DT_ANDROID_RELRSZ);
            }

            if (listTab.count() && listSize.count()) {
                bPresent = true;
                nTagAddress = listTab.at(0).nValue;
                nTagSize = listSize.at(0).nValue;
                nSource = RELOC_SOURCE_DT_RELR;
                bIsRelr = true;
            }
        }

        if (!bPresent) {
            continue;
        }

        if (!bIs64) {
            nTagAddress = (quint32)nTagAddress;
            nTagSize = (quint32)nTagSize;
        }

        qint64 nOffset = addressToOffset(pMemoryMap, (XADDR)nTagAddress);
        qint64 nSize = _xelfClampSize(nOffset, nTagSize, nTotalSize);

        if (nSize <= 0) {
            continue;
        }

        if (bIsRelr) {
            QList<XADDR> listAddresses;
            QList<qint64> listWordOffsets;

            _xelfExpandRelr(this, nOffset, nSize, bIs64, bIsBigEndian, pPdStruct, XELF_MAX_RECORDS - listResult.count(), &listAddresses, &listWordOffsets);

            quint32 nRelativeType = _xelfRelativeType(nMachine);
            qint32 nNumberOfAddresses = listAddresses.count();

            for (qint32 j = 0; j < nNumberOfAddresses; j++) {
                RELOC_RECORD record = {};
                record.nOffset = listWordOffsets.at(j);
                record.nSource = nSource;
                record.nTableIndex = -1;
                record.bIsRelr = true;
                record.nAddress = listAddresses.at(j);
                record.nType = nRelativeType;
                record.sTypeName = mapTypes.value(nRelativeType);
                record.nTargetSection = -1;

                listResult.append(record);
            }
        } else {
            qint64 nEntrySize = 0;

            if (bIs64) {
                nEntrySize = bIsRela ? 24 : 16;
            } else {
                nEntrySize = bIsRela ? 12 : 8;
            }

            qint64 nNumberOfEntries = nSize / nEntrySize;

            for (qint64 j = 0; (j < nNumberOfEntries) && (listResult.count() < XELF_MAX_RECORDS) && isPdStructNotCanceled(pPdStruct); j++) {
                qint64 nEntryOffset = nOffset + j * nEntrySize;

                // DT_JMPREL is often inside DT_RELA/DT_REL: report each entry once
                if (stOffsets.contains(nEntryOffset)) {
                    continue;
                }

                stOffsets.insert(nEntryOffset);

                RELOC_RECORD record = {};
                record.nOffset = nEntryOffset;
                record.nSource = nSource;
                record.nTableIndex = -1;
                record.bIsRela = bIsRela;
                record.nTargetSection = -1;

                _xelfReadRelocEntry(this, &relocCache, record.nOffset, bIs64, bIsBigEndian, bIsRela, bIsMIPS64, &record);

                record.sTypeName = mapTypes.value(bIsMIPS64 ? (record.nType & 0xFF) : record.nType);

                if (record.nSymbol != 0) {
                    record.sSymbolName = _xelfGetSymbolName(this, context, record.nSymbol, bIs64, bIsBigEndian);
                }

                listResult.append(record);
            }
        }
    }

    return listResult;
}

QList<XADDR> XELF::_expandRelr(qint64 nOffset, qint64 nSize, bool bIs64, bool bIsBigEndian, PDSTRUCT *pPdStruct)
{
    QList<XADDR> listResult;
    QList<qint64> listWordOffsets;

    nSize = _xelfClampSize(nOffset, nSize, getSize());

    _xelfExpandRelr(this, nOffset, nSize, bIs64, bIsBigEndian, pPdStruct, XELF_MAX_RECORDS, &listResult, &listWordOffsets);

    return listResult;
}

QMap<quint64, QString> XELF::getRelTypes(quint16 nMachine)
{
    return _xelfRelTypes(nMachine, PREFIX_R);
}

QMap<quint64, QString> XELF::getRelTypesS(quint16 nMachine)
{
    return _xelfRelTypes(nMachine, QString());
}

QString XELF::getRelTypeName(quint16 nMachine, quint32 nType)
{
    return _xelfRelTypes(nMachine, PREFIX_R).value(nType);
}

QList<XELF::SYMBOL_RECORD> XELF::getSymbolRecords(quint32 nSectionType, PDSTRUCT *pPdStruct)
{
    QList<SYMBOL_RECORD> listResult;

    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(-1);

    qint32 nNumberOfSections = listSectionHeaders.count();

    for (qint32 i = 0; (i < nNumberOfSections) && isPdStructNotCanceled(pPdStruct); i++) {
        if (listSectionHeaders.at(i).sh_type == nSectionType) {
            listResult.append(getSymbolRecords(&listSectionHeaders, i, pPdStruct));
        }
    }

    return listResult;
}

// Fill the symbol records of one table; shared by the section and the DT_SYMTAB variants
static void _xelfReadSymbols(XELF *pELF, QList<XELF::SYMBOL_RECORD> *pListResult, qint64 nOffset, qint64 nCount, qint32 nTableIndex, qint64 nStringTableOffset,
                             qint64 nStringTableSize, qint64 nXIndexOffset, qint64 nXIndexSize, QList<quint16> *pListVersym, QMap<quint32, QString> *pMapVersions,
                             XBinary::PDSTRUCT *pPdStruct)
{
    bool bIs64 = pELF->is64();
    bool bIsBigEndian = pELF->isBigEndian();
    qint64 nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);
    QByteArray baStringTable = _xelfReadStringTable(pELF, nStringTableOffset, nStringTableSize);
    bool bStringTableCached = (baStringTable.size() > 0) && (baStringTable.size() == nStringTableSize);
    _XELF_READ_CACHE symbolCache;
    _XELF_READ_CACHE xindexCache;
    _xelfCacheInit(&symbolCache);
    _xelfCacheInit(&xindexCache);

    for (qint64 i = 0; (i < nCount) && XBinary::isPdStructNotCanceled(pPdStruct); i++) {
        XELF::SYMBOL_RECORD record = {};
        record.nOffset = nOffset + i * nEntrySize;
        record.nTableIndex = nTableIndex;
        record.nIndex = (quint32)i;

        record.nName = (quint32)_xelfCacheRead(pELF, &symbolCache, record.nOffset, 4, bIsBigEndian);

        if (bIs64) {
            // Elf64_Sym: st_name, st_info, st_other, st_shndx, st_value, st_size
            record.nInfo = (quint8)_xelfCacheRead(pELF, &symbolCache, record.nOffset + 4, 1, bIsBigEndian);
            record.nOther = (quint8)_xelfCacheRead(pELF, &symbolCache, record.nOffset + 5, 1, bIsBigEndian);
            record.nShndx = (quint16)_xelfCacheRead(pELF, &symbolCache, record.nOffset + 6, 2, bIsBigEndian);
            record.nValue = _xelfCacheRead(pELF, &symbolCache, record.nOffset + 8, 8, bIsBigEndian);
            record.nSize = _xelfCacheRead(pELF, &symbolCache, record.nOffset + 16, 8, bIsBigEndian);
        } else {
            // Elf32_Sym: st_name, st_value, st_size, st_info, st_other, st_shndx
            record.nValue = _xelfCacheRead(pELF, &symbolCache, record.nOffset + 4, 4, bIsBigEndian);
            record.nSize = _xelfCacheRead(pELF, &symbolCache, record.nOffset + 8, 4, bIsBigEndian);
            record.nInfo = (quint8)_xelfCacheRead(pELF, &symbolCache, record.nOffset + 12, 1, bIsBigEndian);
            record.nOther = (quint8)_xelfCacheRead(pELF, &symbolCache, record.nOffset + 13, 1, bIsBigEndian);
            record.nShndx = (quint16)_xelfCacheRead(pELF, &symbolCache, record.nOffset + 14, 2, bIsBigEndian);
        }

        record.nBind = record.nInfo >> 4;
        record.nType = record.nInfo & 0x0F;
        record.nVisibility = record.nOther & 0x03;
        record.nSectionIndex = record.nShndx;

        if (record.nShndx == XELF_DEF::S_SHN_XINDEX) {
            record.bIsXIndex = true;

            if ((nXIndexOffset >= 0) && ((i * 4 + 4) <= nXIndexSize)) {
                record.nSectionIndex = (quint32)_xelfCacheRead(pELF, &xindexCache, nXIndexOffset + i * 4, 4, bIsBigEndian);
            }
        }

        if ((record.nName != 0) && (record.nName < 0x7FFFFFFF) && (nStringTableOffset >= 0)) {
            if (bStringTableCached) {
                record.sName = _xelfStringFromTable(&baStringTable, record.nName);
            } else {
                record.sName = pELF->getStringFromIndex(nStringTableOffset, nStringTableSize, (qint32)record.nName);
            }
        }

        if (pListVersym && (i < pListVersym->count())) {
            record.bHasVersion = true;
            record.nVersym = pListVersym->at((qint32)i);
            record.bVersionHidden = (record.nVersym & XELF_DEF::S_VERSYM_HIDDEN) != 0;

            quint32 nVersionIndex = record.nVersym & XELF_DEF::S_VERSYM_VERSION;

            if ((nVersionIndex > XELF_DEF::S_VER_NDX_GLOBAL) && pMapVersions) {
                record.sVersion = pMapVersions->value(nVersionIndex);
            }
        }

        pListResult->append(record);
    }
}

QList<XELF::SYMBOL_RECORD> XELF::getSymbolRecords(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders, qint32 nSection, PDSTRUCT *pPdStruct)
{
    QList<SYMBOL_RECORD> listResult;

    if ((!pListSectionHeaders) || (nSection < 0) || (nSection >= pListSectionHeaders->count())) {
        return listResult;
    }

    const XELF_DEF::Elf_Shdr &shdr = pListSectionHeaders->at(nSection);

    if ((shdr.sh_type != XELF_DEF::S_SHT_SYMTAB) && (shdr.sh_type != XELF_DEF::S_SHT_DYNSYM)) {
        return listResult;
    }

    bool bIs64 = is64();
    qint64 nTotalSize = getSize();
    qint64 nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);
    qint32 nNumberOfSections = pListSectionHeaders->count();

    qint64 nOffset = (qint64)shdr.sh_offset;
    qint64 nCount = qMin(_xelfClampSize(nOffset, (qint64)shdr.sh_size, nTotalSize) / nEntrySize, (qint64)XELF_MAX_RECORDS);

    qint64 nStringTableOffset = -1;
    qint64 nStringTableSize = 0;

    if (shdr.sh_link < (quint32)nNumberOfSections) {
        const XELF_DEF::Elf_Shdr &strShdr = pListSectionHeaders->at((qint32)shdr.sh_link);
        nStringTableOffset = (qint64)strShdr.sh_offset;
        nStringTableSize = _xelfClampSize(nStringTableOffset, (qint64)strShdr.sh_size, nTotalSize);
    }

    qint64 nXIndexOffset = -1;
    qint64 nXIndexSize = 0;
    qint32 nVersymSection = -1;
    qint32 nVerdefSection = -1;
    qint32 nVerneedSection = -1;

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        const XELF_DEF::Elf_Shdr &other = pListSectionHeaders->at(i);

        if ((other.sh_type == XELF_DEF::S_SHT_SYMTAB_SHNDX) && (other.sh_link == (quint32)nSection) && (nXIndexOffset == -1)) {
            nXIndexOffset = (qint64)other.sh_offset;
            nXIndexSize = _xelfClampSize(nXIndexOffset, (qint64)other.sh_size, nTotalSize);
        } else if ((other.sh_type == XELF_DEF::S_SHT_GNU_versym) && (other.sh_link == (quint32)nSection) && (nVersymSection == -1)) {
            nVersymSection = i;
        } else if ((other.sh_type == XELF_DEF::S_SHT_GNU_verdef) && (nVerdefSection == -1)) {
            nVerdefSection = i;
        } else if ((other.sh_type == XELF_DEF::S_SHT_GNU_verneed) && (nVerneedSection == -1)) {
            nVerneedSection = i;
        }
    }

    QList<quint16> listVersym;
    QMap<quint32, QString> mapVersions;
    bool bVersions = false;

    if (nVersymSection != -1) {
        const XELF_DEF::Elf_Shdr &versymShdr = pListSectionHeaders->at(nVersymSection);
        qint64 nVersymOffset = (qint64)versymShdr.sh_offset;
        listVersym = _getVersymList(nVersymOffset, _xelfClampSize(nVersymOffset, (qint64)versymShdr.sh_size, nTotalSize) / 2, pPdStruct);
        bVersions = true;

        QList<VERDEF_RECORD> listVerdefs;
        QList<VERNEED_RECORD> listVerneeds;

        for (qint32 nPass = 0; nPass < 2; nPass++) {
            qint32 nIndex = (nPass == 0) ? nVerdefSection : nVerneedSection;

            if (nIndex == -1) {
                continue;
            }

            const XELF_DEF::Elf_Shdr &verShdr = pListSectionHeaders->at(nIndex);
            qint64 nVerStrOffset = -1;
            qint64 nVerStrSize = 0;

            if (verShdr.sh_link < (quint32)nNumberOfSections) {
                const XELF_DEF::Elf_Shdr &strShdr = pListSectionHeaders->at((qint32)verShdr.sh_link);
                nVerStrOffset = (qint64)strShdr.sh_offset;
                nVerStrSize = _xelfClampSize(nVerStrOffset, (qint64)strShdr.sh_size, nTotalSize);
            }

            if (nPass == 0) {
                listVerdefs = _getVerdefRecords((qint64)verShdr.sh_offset, (qint64)verShdr.sh_size, verShdr.sh_info, nVerStrOffset, nVerStrSize, pPdStruct);
            } else {
                listVerneeds = _getVerneedRecords((qint64)verShdr.sh_offset, (qint64)verShdr.sh_size, verShdr.sh_info, nVerStrOffset, nVerStrSize, pPdStruct);
            }
        }

        mapVersions = getVersionNames(&listVerdefs, &listVerneeds);
    }

    _xelfReadSymbols(this, &listResult, nOffset, nCount, nSection, nStringTableOffset, nStringTableSize, nXIndexOffset, nXIndexSize, bVersions ? &listVersym : nullptr,
                     &mapVersions, pPdStruct);

    return listResult;
}

QList<XELF::SYMBOL_RECORD> XELF::getDynamicSymbolRecords(PDSTRUCT *pPdStruct)
{
    _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);
    QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(-1);
    QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

    return getDynamicSymbolRecords(&memoryMap, &listTagStructs, pPdStruct);
}

QList<XELF::SYMBOL_RECORD> XELF::getDynamicSymbolRecords(_MEMORY_MAP *pMemoryMap, QList<TAG_STRUCT> *pListTagStructs, PDSTRUCT *pPdStruct)
{
    QList<SYMBOL_RECORD> listResult;

    if ((!pMemoryMap) || (!pListTagStructs)) {
        return listResult;
    }

    bool bIs64 = is64();
    qint64 nTotalSize = getSize();
    qint64 nEntrySize = bIs64 ? (qint64)sizeof(XELF_DEF::Elf64_Sym) : (qint64)sizeof(XELF_DEF::Elf32_Sym);

    qint64 nOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_SYMTAB, bIs64);

    if (nOffset < 0) {
        return listResult;
    }

    qint64 nCount = getDynamicSymbolCount(pMemoryMap, pListTagStructs, pPdStruct);
    nCount = qMin(nCount, _xelfClampSize(nOffset, nTotalSize, nTotalSize) / nEntrySize);

    qint64 nStringTableOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_STRTAB, bIs64);
    qint64 nStringTableSize = _xelfClampSize(nStringTableOffset, _xelfTagValue(pListTagStructs, XELF_DEF::S_DT_STRSZ, bIs64, 0), nTotalSize);

    QList<quint16> listVersym;
    QMap<quint32, QString> mapVersions;
    bool bVersions = false;

    qint64 nVersymOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_VERSYM, bIs64);

    if (nVersymOffset >= 0) {
        listVersym = _getVersymList(nVersymOffset, nCount, pPdStruct);
        bVersions = true;

        QList<VERDEF_RECORD> listVerdefs;
        QList<VERNEED_RECORD> listVerneeds;

        qint64 nVerdefOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_VERDEF, bIs64);
        qint64 nVerneedOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_VERNEED, bIs64);

        if (nVerdefOffset >= 0) {
            listVerdefs = _getVerdefRecords(nVerdefOffset, nTotalSize, (quint32)_xelfTagValue(pListTagStructs, XELF_DEF::S_DT_VERDEFNUM, bIs64, 0), nStringTableOffset,
                                            nStringTableSize, pPdStruct);
        }

        if (nVerneedOffset >= 0) {
            listVerneeds = _getVerneedRecords(nVerneedOffset, nTotalSize, (quint32)_xelfTagValue(pListTagStructs, XELF_DEF::S_DT_VERNEEDNUM, bIs64, 0),
                                              nStringTableOffset, nStringTableSize, pPdStruct);
        }

        mapVersions = getVersionNames(&listVerdefs, &listVerneeds);
    }

    _xelfReadSymbols(this, &listResult, nOffset, nCount, -1, nStringTableOffset, nStringTableSize, -1, 0, bVersions ? &listVersym : nullptr, &mapVersions, pPdStruct);

    return listResult;
}

qint64 XELF::getDynamicSymbolCount(_MEMORY_MAP *pMemoryMap, QList<TAG_STRUCT> *pListTagStructs, PDSTRUCT *pPdStruct)
{
    qint64 nResult = 0;

    if ((!pMemoryMap) || (!pListTagStructs)) {
        return nResult;
    }

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    qint64 nHashOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_HASH, bIs64);
    qint64 nGnuHashOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_GNU_HASH, bIs64);

    if ((nHashOffset >= 0) && checkOffsetSize(nHashOffset, 8)) {
        // DT_HASH: nbucket, nchain; nchain == number of symbols
        nResult = read_uint32(nHashOffset + 4, bIsBigEndian);
    } else if ((nGnuHashOffset >= 0) && checkOffsetSize(nGnuHashOffset, 16)) {
        quint32 nNumberOfBuckets = read_uint32(nGnuHashOffset + 0, bIsBigEndian);
        quint32 nSymOffset = read_uint32(nGnuHashOffset + 4, bIsBigEndian);
        quint32 nBloomSize = read_uint32(nGnuHashOffset + 8, bIsBigEndian);

        qint64 nBucketsOffset = nGnuHashOffset + 16 + (qint64)nBloomSize * (bIs64 ? 8 : 4);

        if (checkOffsetSize(nBucketsOffset, (qint64)nNumberOfBuckets * 4)) {
            qint64 nChainsOffset = nBucketsOffset + (qint64)nNumberOfBuckets * 4;
            quint32 nMaxIndex = 0;

            for (quint32 i = 0; (i < nNumberOfBuckets) && isPdStructNotCanceled(pPdStruct); i++) {
                nMaxIndex = qMax(nMaxIndex, read_uint32(nBucketsOffset + (qint64)i * 4, bIsBigEndian));
            }

            if (nMaxIndex < nSymOffset) {
                nResult = nSymOffset;
            } else {
                qint64 nIndex = nMaxIndex;
                qint64 nTotalSize = getSize();

                // Walk the last chain until the end bit; stops at the end of the device
                while (isPdStructNotCanceled(pPdStruct)) {
                    qint64 nChainOffset = nChainsOffset + (nIndex - (qint64)nSymOffset) * 4;

                    if ((nChainOffset < 0) || ((nChainOffset + 4) > nTotalSize)) {
                        break;
                    }

                    quint32 nHash = read_uint32(nChainOffset, bIsBigEndian);
                    nIndex++;

                    if (nHash & 1) {
                        break;
                    }
                }

                nResult = nIndex;
            }
        }
    }

    return qMin(nResult, (qint64)XELF_MAX_RECORDS);
}

QList<XELF::VERDEF_RECORD> XELF::getVerdefRecords(PDSTRUCT *pPdStruct)
{
    QList<VERDEF_RECORD> listResult;

    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(-1);
    qint32 nNumberOfSections = listSectionHeaders.count();
    qint64 nTotalSize = getSize();
    bool bFound = false;

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        const XELF_DEF::Elf_Shdr &shdr = listSectionHeaders.at(i);

        if (shdr.sh_type == XELF_DEF::S_SHT_GNU_verdef) {
            qint64 nStringTableOffset = -1;
            qint64 nStringTableSize = 0;

            if (shdr.sh_link < (quint32)nNumberOfSections) {
                nStringTableOffset = (qint64)listSectionHeaders.at((qint32)shdr.sh_link).sh_offset;
                nStringTableSize = _xelfClampSize(nStringTableOffset, (qint64)listSectionHeaders.at((qint32)shdr.sh_link).sh_size, nTotalSize);
            }

            listResult = _getVerdefRecords((qint64)shdr.sh_offset, (qint64)shdr.sh_size, shdr.sh_info, nStringTableOffset, nStringTableSize, pPdStruct);
            bFound = true;
            break;
        }
    }

    if (!bFound) {
        bool bIs64 = is64();
        _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);
        QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(-1);
        QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

        qint64 nOffset = _xelfTagOffset(this, &memoryMap, &listTagStructs, XELF_DEF::S_DT_VERDEF, bIs64);

        if (nOffset >= 0) {
            qint64 nStringTableOffset = _xelfTagOffset(this, &memoryMap, &listTagStructs, XELF_DEF::S_DT_STRTAB, bIs64);
            qint64 nStringTableSize = _xelfClampSize(nStringTableOffset, _xelfTagValue(&listTagStructs, XELF_DEF::S_DT_STRSZ, bIs64, 0), nTotalSize);

            listResult = _getVerdefRecords(nOffset, nTotalSize, (quint32)_xelfTagValue(&listTagStructs, XELF_DEF::S_DT_VERDEFNUM, bIs64, 0), nStringTableOffset,
                                           nStringTableSize, pPdStruct);
        }
    }

    return listResult;
}

QList<XELF::VERNEED_RECORD> XELF::getVerneedRecords(PDSTRUCT *pPdStruct)
{
    QList<VERNEED_RECORD> listResult;

    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(-1);
    qint32 nNumberOfSections = listSectionHeaders.count();
    qint64 nTotalSize = getSize();
    bool bFound = false;

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        const XELF_DEF::Elf_Shdr &shdr = listSectionHeaders.at(i);

        if (shdr.sh_type == XELF_DEF::S_SHT_GNU_verneed) {
            qint64 nStringTableOffset = -1;
            qint64 nStringTableSize = 0;

            if (shdr.sh_link < (quint32)nNumberOfSections) {
                nStringTableOffset = (qint64)listSectionHeaders.at((qint32)shdr.sh_link).sh_offset;
                nStringTableSize = _xelfClampSize(nStringTableOffset, (qint64)listSectionHeaders.at((qint32)shdr.sh_link).sh_size, nTotalSize);
            }

            listResult = _getVerneedRecords((qint64)shdr.sh_offset, (qint64)shdr.sh_size, shdr.sh_info, nStringTableOffset, nStringTableSize, pPdStruct);
            bFound = true;
            break;
        }
    }

    if (!bFound) {
        bool bIs64 = is64();
        _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);
        QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(-1);
        QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

        qint64 nOffset = _xelfTagOffset(this, &memoryMap, &listTagStructs, XELF_DEF::S_DT_VERNEED, bIs64);

        if (nOffset >= 0) {
            qint64 nStringTableOffset = _xelfTagOffset(this, &memoryMap, &listTagStructs, XELF_DEF::S_DT_STRTAB, bIs64);
            qint64 nStringTableSize = _xelfClampSize(nStringTableOffset, _xelfTagValue(&listTagStructs, XELF_DEF::S_DT_STRSZ, bIs64, 0), nTotalSize);

            listResult = _getVerneedRecords(nOffset, nTotalSize, (quint32)_xelfTagValue(&listTagStructs, XELF_DEF::S_DT_VERNEEDNUM, bIs64, 0), nStringTableOffset,
                                            nStringTableSize, pPdStruct);
        }
    }

    return listResult;
}

QList<quint16> XELF::getVersymList(PDSTRUCT *pPdStruct)
{
    QList<quint16> listResult;

    QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(-1);
    qint32 nNumberOfSections = listSectionHeaders.count();
    bool bFound = false;

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        const XELF_DEF::Elf_Shdr &shdr = listSectionHeaders.at(i);

        if (shdr.sh_type == XELF_DEF::S_SHT_GNU_versym) {
            qint64 nOffset = (qint64)shdr.sh_offset;
            listResult = _getVersymList(nOffset, _xelfClampSize(nOffset, (qint64)shdr.sh_size, getSize()) / 2, pPdStruct);
            bFound = true;
            break;
        }
    }

    if (!bFound) {
        bool bIs64 = is64();
        _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);
        QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(-1);
        QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

        qint64 nOffset = _xelfTagOffset(this, &memoryMap, &listTagStructs, XELF_DEF::S_DT_VERSYM, bIs64);

        if (nOffset >= 0) {
            listResult = _getVersymList(nOffset, getDynamicSymbolCount(&memoryMap, &listTagStructs, pPdStruct), pPdStruct);
        }
    }

    return listResult;
}

QList<XELF::VERDEF_RECORD> XELF::_getVerdefRecords(qint64 nOffset, qint64 nSize, quint32 nCount, qint64 nStringTableOffset, qint64 nStringTableSize,
                                                   PDSTRUCT *pPdStruct)
{
    QList<VERDEF_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();
    nSize = _xelfClampSize(nOffset, nSize, getSize());
    nCount = qMin(nCount, (quint32)0x10000);

    qint64 nPos = 0;

    for (quint32 i = 0; (i < nCount) && isPdStructNotCanceled(pPdStruct); i++) {
        if ((nPos < 0) || ((nPos + 20) > nSize)) {
            break;
        }

        VERDEF_RECORD record = {};
        record.nOffset = nOffset + nPos;
        record.verdef.vd_version = read_uint16(record.nOffset + 0, bIsBigEndian);
        record.verdef.vd_flags = read_uint16(record.nOffset + 2, bIsBigEndian);
        record.verdef.vd_ndx = read_uint16(record.nOffset + 4, bIsBigEndian);
        record.verdef.vd_cnt = read_uint16(record.nOffset + 6, bIsBigEndian);
        record.verdef.vd_hash = read_uint32(record.nOffset + 8, bIsBigEndian);
        record.verdef.vd_aux = read_uint32(record.nOffset + 12, bIsBigEndian);
        record.verdef.vd_next = read_uint32(record.nOffset + 16, bIsBigEndian);

        qint64 nAuxPos = nPos + (qint64)record.verdef.vd_aux;

        for (quint32 j = 0; (j < record.verdef.vd_cnt) && (j < 0x100); j++) {
            if ((nAuxPos + 8) > nSize) {
                break;
            }

            quint32 nName = read_uint32(nOffset + nAuxPos + 0, bIsBigEndian);
            quint32 nNext = read_uint32(nOffset + nAuxPos + 4, bIsBigEndian);

            QString sName;

            if ((nName < 0x7FFFFFFF) && (nStringTableOffset >= 0)) {
                sName = getStringFromIndex(nStringTableOffset, nStringTableSize, (qint32)nName);
            }

            record.listNames.append(sName);

            if (nNext == 0) {
                break;
            }

            nAuxPos += nNext;
        }

        listResult.append(record);

        if (record.verdef.vd_next == 0) {
            break;
        }

        nPos += record.verdef.vd_next;
    }

    return listResult;
}

QList<XELF::VERNEED_RECORD> XELF::_getVerneedRecords(qint64 nOffset, qint64 nSize, quint32 nCount, qint64 nStringTableOffset, qint64 nStringTableSize,
                                                     PDSTRUCT *pPdStruct)
{
    QList<VERNEED_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();
    nSize = _xelfClampSize(nOffset, nSize, getSize());
    nCount = qMin(nCount, (quint32)0x10000);

    qint64 nPos = 0;

    for (quint32 i = 0; (i < nCount) && isPdStructNotCanceled(pPdStruct); i++) {
        if ((nPos < 0) || ((nPos + 16) > nSize)) {
            break;
        }

        VERNEED_RECORD record = {};
        record.nOffset = nOffset + nPos;
        record.verneed.vn_version = read_uint16(record.nOffset + 0, bIsBigEndian);
        record.verneed.vn_cnt = read_uint16(record.nOffset + 2, bIsBigEndian);
        record.verneed.vn_file = read_uint32(record.nOffset + 4, bIsBigEndian);
        record.verneed.vn_aux = read_uint32(record.nOffset + 8, bIsBigEndian);
        record.verneed.vn_next = read_uint32(record.nOffset + 12, bIsBigEndian);

        if ((record.verneed.vn_file < 0x7FFFFFFF) && (nStringTableOffset >= 0)) {
            record.sFile = getStringFromIndex(nStringTableOffset, nStringTableSize, (qint32)record.verneed.vn_file);
        }

        qint64 nAuxPos = nPos + (qint64)record.verneed.vn_aux;

        for (quint32 j = 0; (j < record.verneed.vn_cnt) && (j < 0x1000); j++) {
            if ((nAuxPos + 16) > nSize) {
                break;
            }

            VERNAUX_RECORD aux = {};
            aux.nOffset = nOffset + nAuxPos;
            aux.vernaux.vna_hash = read_uint32(aux.nOffset + 0, bIsBigEndian);
            aux.vernaux.vna_flags = read_uint16(aux.nOffset + 4, bIsBigEndian);
            aux.vernaux.vna_other = read_uint16(aux.nOffset + 6, bIsBigEndian);
            aux.vernaux.vna_name = read_uint32(aux.nOffset + 8, bIsBigEndian);
            aux.vernaux.vna_next = read_uint32(aux.nOffset + 12, bIsBigEndian);

            if ((aux.vernaux.vna_name < 0x7FFFFFFF) && (nStringTableOffset >= 0)) {
                aux.sName = getStringFromIndex(nStringTableOffset, nStringTableSize, (qint32)aux.vernaux.vna_name);
            }

            record.listAux.append(aux);

            if (aux.vernaux.vna_next == 0) {
                break;
            }

            nAuxPos += aux.vernaux.vna_next;
        }

        listResult.append(record);

        if (record.verneed.vn_next == 0) {
            break;
        }

        nPos += record.verneed.vn_next;
    }

    return listResult;
}

QList<quint16> XELF::_getVersymList(qint64 nOffset, qint64 nCount, PDSTRUCT *pPdStruct)
{
    QList<quint16> listResult;

    bool bIsBigEndian = isBigEndian();
    nCount = qMin(nCount, _xelfClampSize(nOffset, nCount * 2, getSize()) / 2);
    nCount = qMin(nCount, (qint64)XELF_MAX_RECORDS);

    for (qint64 i = 0; (i < nCount) && isPdStructNotCanceled(pPdStruct); i++) {
        listResult.append(read_uint16(nOffset + i * 2, bIsBigEndian));
    }

    return listResult;
}

QMap<quint32, QString> XELF::getVersionNames(QList<VERDEF_RECORD> *pListVerdefs, QList<VERNEED_RECORD> *pListVerneeds)
{
    QMap<quint32, QString> mapResult;

    if (pListVerdefs) {
        qint32 nNumberOfRecords = pListVerdefs->count();

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            const VERDEF_RECORD &record = pListVerdefs->at(i);

            if (record.listNames.count()) {
                mapResult.insert(record.verdef.vd_ndx, record.listNames.at(0));
            }
        }
    }

    if (pListVerneeds) {
        qint32 nNumberOfRecords = pListVerneeds->count();

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            const VERNEED_RECORD &record = pListVerneeds->at(i);
            qint32 nNumberOfAux = record.listAux.count();

            for (qint32 j = 0; j < nNumberOfAux; j++) {
                mapResult.insert(record.listAux.at(j).vernaux.vna_other & XELF_DEF::S_VERSYM_VERSION, record.listAux.at(j).sName);
            }
        }
    }

    return mapResult;
}

QMap<quint64, QString> XELF::getStVisibilitiesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XELF_StVisibilities, sizeof(_TABLE_XELF_StVisibilities) / sizeof(XBinary::XIDSTRING));
}

QList<XELF::TAG_STRUCT> XELF::getTagStructsFromSections(QList<XELF_DEF::Elf_Shdr> *pListSectionHeaders, PDSTRUCT *pPdStruct)
{
    QList<TAG_STRUCT> listResult;

    if (!pListSectionHeaders) {
        return listResult;
    }

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();
    qint64 nTotalSize = getSize();

    qint32 nNumberOfSections = pListSectionHeaders->count();

    for (qint32 i = 0; (i < nNumberOfSections) && isPdStructNotCanceled(pPdStruct); i++) {
        const XELF_DEF::Elf_Shdr &shdr = pListSectionHeaders->at(i);

        if (shdr.sh_type == XELF_DEF::S_SHT_DYNAMIC) {
            qint64 nOffset = (qint64)shdr.sh_offset;
            qint64 nSize = _xelfClampSize(nOffset, (qint64)shdr.sh_size, nTotalSize);

            if (nSize > 0) {
                listResult.append(_getTagStructs(nOffset, nSize, bIs64, bIsBigEndian));
            }
        }
    }

    return listResult;
}

QList<XELF::DYNAMIC_RECORD> XELF::getDynamicRecords(PDSTRUCT *pPdStruct)
{
    _MEMORY_MAP memoryMap = getMemoryMap(MAPMODE_UNKNOWN, pPdStruct);
    QList<XELF_DEF::Elf_Phdr> listProgramHeaders = getElf_PhdrList(-1);
    QList<TAG_STRUCT> listTagStructs = getTagStructs(&listProgramHeaders, &memoryMap);

    qint64 nStringTableOffset = -1;
    qint64 nStringTableSize = 0;

    if (listTagStructs.isEmpty()) {
        // No usable PT_DYNAMIC: fall back to SHT_DYNAMIC and its linked string table
        QList<XELF_DEF::Elf_Shdr> listSectionHeaders = getElf_ShdrList(-1);
        listTagStructs = getTagStructsFromSections(&listSectionHeaders, pPdStruct);

        qint32 nNumberOfSections = listSectionHeaders.count();

        for (qint32 i = 0; i < nNumberOfSections; i++) {
            const XELF_DEF::Elf_Shdr &shdr = listSectionHeaders.at(i);

            if ((shdr.sh_type == XELF_DEF::S_SHT_DYNAMIC) && (shdr.sh_link < (quint32)nNumberOfSections)) {
                nStringTableOffset = (qint64)listSectionHeaders.at((qint32)shdr.sh_link).sh_offset;
                nStringTableSize = _xelfClampSize(nStringTableOffset, (qint64)listSectionHeaders.at((qint32)shdr.sh_link).sh_size, getSize());
                break;
            }
        }
    }

    return getDynamicRecords(&memoryMap, &listTagStructs, nStringTableOffset, nStringTableSize, pPdStruct);
}

QList<XELF::DYNAMIC_RECORD> XELF::getDynamicRecords(_MEMORY_MAP *pMemoryMap, QList<TAG_STRUCT> *pListTagStructs, qint64 nStringTableOffset, qint64 nStringTableSize,
                                                    PDSTRUCT *pPdStruct)
{
    QList<DYNAMIC_RECORD> listResult;

    if ((!pMemoryMap) || (!pListTagStructs)) {
        return listResult;
    }

    bool bIs64 = is64();
    quint16 nMachine = getHdr().e_machine;
    qint64 nTotalSize = getSize();

    // DT_STRTAB / DT_STRSZ win when they resolve inside the file
    {
        qint64 nOffset = _xelfTagOffset(this, pMemoryMap, pListTagStructs, XELF_DEF::S_DT_STRTAB, bIs64);
        qint64 nSize = _xelfClampSize(nOffset, _xelfTagValue(pListTagStructs, XELF_DEF::S_DT_STRSZ, bIs64, 0), nTotalSize);

        if (nSize > 0) {
            nStringTableOffset = nOffset;
            nStringTableSize = nSize;
        }
    }

    qint32 nNumberOfTags = pListTagStructs->count();

    for (qint32 i = 0; (i < nNumberOfTags) && isPdStructNotCanceled(pPdStruct); i++) {
        const TAG_STRUCT &tagStruct = pListTagStructs->at(i);

        DYNAMIC_RECORD record = {};
        record.nOffset = tagStruct.nOffset;

        if (bIs64) {
            record.nTag = tagStruct.nTag;
            record.nValue = (quint64)tagStruct.nValue;
        } else {
            record.nTag = (qint64)(quint32)tagStruct.nTag;
            record.nValue = (quint32)tagStruct.nValue;
        }

        record.sTagName = getDynamicTagName(record.nTag, nMachine);
        record.bIsString = isDynamicTagString(record.nTag);

        if (record.bIsString && (nStringTableOffset >= 0) && (record.nValue < (quint64)nStringTableSize)) {
            record.sString = getStringFromIndex(nStringTableOffset, nStringTableSize, (qint32)record.nValue);
        }

        listResult.append(record);
    }

    return listResult;
}

QString XELF::getDynamicTagName(qint64 nTag, quint16 nMachine)
{
    QString sResult;

    XBinary::XIDSTRING *pArchTable = nullptr;
    qint32 nArchCount = 0;

    if (nMachine == XELF_DEF::S_EM_MIPS) {
        qint32 nFixCount = sizeof(_TABLE_XELF_DynamicTags_Ext_MIPS) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nFixCount; i++) {
            if ((qint64)_TABLE_XELF_DynamicTags_Ext_MIPS[i].nID == nTag) {
                sResult = PREFIX_DT + "_" + _TABLE_XELF_DynamicTags_Ext_MIPS[i].sString;
                break;
            }
        }

        pArchTable = _TABLE_XELF_DynamicTags_MIPS;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_MIPS) / sizeof(XBinary::XIDSTRING) - 1;  // without the MIPS_NUM count entry
    } else if (nMachine == XELF_DEF::S_EM_AARCH64) {
        pArchTable = _TABLE_XELF_DynamicTags_Ext_AARCH64;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_Ext_AARCH64) / sizeof(XBinary::XIDSTRING);
    } else if (nMachine == XELF_DEF::S_EM_PPC) {
        pArchTable = _TABLE_XELF_DynamicTags_Ext_PPC;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_Ext_PPC) / sizeof(XBinary::XIDSTRING);
    } else if (nMachine == XELF_DEF::S_EM_PPC64) {
        pArchTable = _TABLE_XELF_DynamicTags_Ext_PPC64;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_Ext_PPC64) / sizeof(XBinary::XIDSTRING);
    } else if (nMachine == XELF_DEF::S_EM_RISCV) {
        pArchTable = _TABLE_XELF_DynamicTags_Ext_RISCV;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_Ext_RISCV) / sizeof(XBinary::XIDSTRING);
    } else if ((nMachine == XELF_DEF::S_EM_SPARC) || (nMachine == XELF_DEF::S_EM_SPARC32PLUS) || (nMachine == XELF_DEF::S_EM_SPARCV9)) {
        pArchTable = _TABLE_XELF_DynamicTags_SPARC;
        nArchCount = sizeof(_TABLE_XELF_DynamicTags_SPARC) / sizeof(XBinary::XIDSTRING);
    }

    for (qint32 i = 0; (i < nArchCount) && sResult.isEmpty(); i++) {
        if ((qint64)pArchTable[i].nID == nTag) {
            sResult = PREFIX_DT + "_" + pArchTable[i].sString;
            break;
        }
    }

    if (sResult.isEmpty()) {
        qint32 nCount = sizeof(_TABLE_XELF_DynamicTags_Ext) / sizeof(XBinary::XIDSTRING);

        for (qint32 i = 0; i < nCount; i++) {
            if ((qint64)_TABLE_XELF_DynamicTags_Ext[i].nID == nTag) {
                sResult = PREFIX_DT + "_" + _TABLE_XELF_DynamicTags_Ext[i].sString;
                break;
            }
        }
    }

    return sResult;
}

bool XELF::isDynamicTagString(qint64 nTag)
{
    return (nTag == XELF_DEF::S_DT_NEEDED) || (nTag == XELF_DEF::S_DT_SONAME) || (nTag == XELF_DEF::S_DT_RPATH) || (nTag == XELF_DEF::S_DT_RUNPATH) ||
           (nTag == 0x6ffffefa) || (nTag == XELF_DEF::S_DT_DEPAUDIT) || (nTag == XELF_DEF::S_DT_AUDIT) || (nTag == XELF_DEF::S_DT_AUXILIARY) ||
           (nTag == XELF_DEF::S_DT_FILTER);
}
