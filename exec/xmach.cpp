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
#include "xmach.h"

namespace {
bool xmachAreOpcodeArgumentsValid(char *pData, XADDR nAddress, qint64 nSize, QList<XBinary::OPCODE> *pListOpcodes, XBinary::OPCODE_STATUS *pOpcodeStatus)
{
    if (!pOpcodeStatus) {
        return false;
    }

    if (!pData || !pListOpcodes || (nSize <= 0) || ((XADDR)nSize > (std::numeric_limits<XADDR>::max)() - nAddress)) {
        *pOpcodeStatus = XBinary::OPCODE_STATUS_END;
        return false;
    }

    return true;
}

const XMACH::COMMAND_RECORD *xmachFindCommandRecord(quint32 nCommandID, qint32 nIndex, const QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    const XMACH::COMMAND_RECORD *pResult = nullptr;

    if (pListCommandRecords && (nIndex >= 0)) {
        qint32 nCurrentIndex = 0;
        qint32 nNumberOfCommands = pListCommandRecords->count();

        for (qint32 i = 0; i < nNumberOfCommands; i++) {
            const XMACH::COMMAND_RECORD &record = pListCommandRecords->at(i);

            if (record.nId == nCommandID) {
                if (nCurrentIndex == nIndex) {
                    pResult = &record;

                    break;
                }

                nCurrentIndex++;
            }
        }
    }

    return pResult;
}

// Readers over an in-memory linkedit blob. Every read is bounded by the blob; a value that
// does not fit (ULEB/SLEB longer than 10 bytes or with bits beyond 64) fails.
bool xmachReadUleb(const QByteArray &baData, qint64 *pnPos, quint64 *pnValue)
{
    quint64 nResult = 0;
    quint32 nShift = 0;
    qint64 nPos = *pnPos;
    qint64 nSize = baData.size();
    const char *pData = baData.constData();

    for (qint32 i = 0; i < 10; i++) {
        if (nPos >= nSize) {
            return false;
        }

        quint8 nByte = (quint8)pData[nPos++];

        if ((i == 9) && (((nByte & 0x7F) > 1) || (nByte & 0x80))) {
            return false;
        }

        nResult |= ((quint64)(nByte & 0x7F) << nShift);
        nShift += 7;

        if ((nByte & 0x80) == 0) {
            *pnPos = nPos;
            *pnValue = nResult;

            return true;
        }
    }

    return false;
}

bool xmachReadSleb(const QByteArray &baData, qint64 *pnPos, qint64 *pnValue)
{
    quint64 nResult = 0;
    quint32 nShift = 0;
    qint64 nPos = *pnPos;
    qint64 nSize = baData.size();
    const char *pData = baData.constData();

    for (qint32 i = 0; i < 10; i++) {
        if (nPos >= nSize) {
            return false;
        }

        quint8 nByte = (quint8)pData[nPos++];

        nResult |= ((quint64)(nByte & 0x7F) << nShift);
        nShift += 7;

        if ((nByte & 0x80) == 0) {
            if ((nShift < 64) && (nByte & 0x40)) {
                nResult |= ((~(quint64)0) << nShift);
            }

            *pnPos = nPos;
            *pnValue = (qint64)nResult;

            return true;
        }
    }

    return false;
}

bool xmachReadCString(const QByteArray &baData, qint64 *pnPos, qint64 nLimit, QString *psValue)
{
    qint64 nPos = *pnPos;
    qint64 nEnd = qMin(nLimit, (qint64)baData.size());
    const char *pData = baData.constData();

    for (qint64 i = nPos; i < nEnd; i++) {
        if (pData[i] == 0) {
            *psValue = QString::fromUtf8(pData + nPos, (qint32)(i - nPos));
            *pnPos = i + 1;

            return true;
        }
    }

    return false;
}

const qint32 XMACH_MAX_RECORDS = 0x100000;

// Number of nRecordSize-byte records starting at nOffset that lie inside the file, at most nCount.
qint32 _getFittingRecordCount(XBinary *pBinary, qint64 nOffset, quint32 nCount, qint64 nRecordSize)
{
    qint64 nResult = 0;
    qint64 nFileSize = pBinary->getSize();

    if ((nOffset >= 0) && (nOffset < nFileSize) && (nRecordSize > 0)) {
        nResult = qMin((qint64)nCount, (nFileSize - nOffset) / nRecordSize);
        nResult = qMin(nResult, (qint64)0x7FFFFFFF);
    }

    return (qint32)nResult;
}
const qint64 XMACH_MAX_BLOB_SIZE = 0x4000000;
}  // namespace

XBinary::XCONVERT _TABLE_XMACH_STRUCTID[] = {
    {XMACH::STRUCTID_UNKNOWN, "Unknown", QObject::tr("Unknown")},
    {XMACH::STRUCTID_mach_header, "mach_header", QString("mach_header")},
    {XMACH::STRUCTID_mach_header_64, "mach_header_64", QString("mach_header_64")},
    {XMACH::STRUCTID_load_command, "load_command", QString("load_command")},
    {XMACH::STRUCTID_segment_command, "segment", QString("segment")},
    {XMACH::STRUCTID_segment_command_64, "segment_64", QString("segment_64")},
    {XMACH::STRUCTID_section, "section", QString("section")},
    {XMACH::STRUCTID_section_64, "section_64", QString("section_64")},
    {XMACH::STRUCTID_dylib_command, "dylib_command", QString("dylib_command")},
    {XMACH::STRUCTID_dylinker_command, "dylinker_command", QString("dylinker_command")},
    {XMACH::STRUCTID_rpath_command, "rpath_command", QString("rpath_command")},
    {XMACH::STRUCTID_symtab_command, "symtab_command", QString("symtab_command")},
    {XMACH::STRUCTID_dysymtab_command, "dysymtab_command", QString("dysymtab_command")},
    {XMACH::STRUCTID_uuid_command, "uuid_command", QString("uuid_command")},
    {XMACH::STRUCTID_version_min_command, "version_min_command", QString("version_min_command")},
    {XMACH::STRUCTID_build_version_command, "build_version_command", QString("build_version_command")},
    {XMACH::STRUCTID_source_version_command, "source_version_command", QString("source_version_command")},
    {XMACH::STRUCTID_entry_point_command, "entry_point_command", QString("entry_point_command")},
    {XMACH::STRUCTID_encryption_info_command, "encryption_info_command", QString("encryption_info_command")},
    {XMACH::STRUCTID_encryption_info_command_64, "encryption_info_command_64", QString("encryption_info_command_64")},
    {XMACH::STRUCTID_linkedit_data_command, "linkedit_data_command", QString("linkedit_data_command")},
    {XMACH::STRUCTID_dyld_info_command, "dyld_info_command", QString("dyld_info_command")},
    {XMACH::STRUCTID_nlist, "nlist", QString("nlist")},
    {XMACH::STRUCTID_nlist_64, "nlist_64", QString("nlist_64")},
    {XMACH::STRUCTID_string_table, "string_table", QString("string_table")},
    {XMACH::STRUCTID_indirect_symbol, "indirect_symbol", QString("indirect_symbol")},
    {XMACH::STRUCTID_function_starts, "function_starts", QString("function_starts")},
    {XMACH::STRUCTID_data_in_code, "data_in_code", QString("data_in_code")},
    {XMACH::STRUCTID_chained_fixups_header, "chained_fixups_header", QString("chained_fixups_header")},
    {XMACH::STRUCTID_chained_import, "chained_import", QString("chained_import")},
    {XMACH::STRUCTID_export, "export", QString("export")},
};

XBinary::XIDSTRING _TABLE_XMACH_HeaderMagics[] = {
    {0xfeedface, "MAGIC"},
    {0xcefaedfe, "CIGAM"},
    {0xfeedfacf, "MAGIC_64"},
    {0xcffaedfe, "CIGAM_64"},
};

XBinary::XIDSTRING _TABLE_XMACH_HeaderCpuTypes[] = {
    {1, "VAX"},
    {2, "ROMP"},
    {4, "NS32032"},
    {5, "NS32332"},
    {6, "MC680x0"},
    {7, "I386"},
    {0x1000007, "X86_64"},
    {8, "MIPS"},
    {9, "NS32532"},
    {0xB, "HPPA"},
    {0xC, "ARM"},
    {0x100000C, "ARM64"},
    {0x200000C, "ARM64_32"},
    {0xD, "MC88000"},
    {0xE, "SPARC"},
    {0xF, "I860"},
    {0x10, "I860_LITTLE"},
    {0x11, "RS6000"},
    {0x12, "POWERPC"},
    {0x1000012, "POWERPC64"},
    {255, "VEO"},
};

XBinary::XIDSTRING _TABLE_XMACH_HeaderFileTypes[] = {
    {0x1, "OBJECT"}, {0x2, "EXECUTE"},    {0x3, "FVMLIB"}, {0x4, "CORE"},        {0x5, "PRELOAD"}, {0x6, "DYLIB"},       {0x7, "DYLINKER"},
    {0x8, "BUNDLE"}, {0x9, "DYLIB_STUB"}, {0xa, "DSYM"},   {0xb, "KEXT_BUNDLE"}, {0xc, "FILESET"}, {0xd, "GPU_EXECUTE"}, {0xe, "GPU_DYLIB"},
};

XBinary::XIDSTRING _TABLE_XMACH_HeaderFlags[] = {
    {0x1, "NOUNDEFS"},
    {0x2, "INCRLINK"},
    {0x4, "DYLDLINK"},
    {0x8, "BINDATLOAD"},
    {0x10, "PREBOUND"},
    {0x20, "SPLIT_SEGS"},
    {0x40, "LAZY_INIT"},
    {0x80, "TWOLEVEL"},
    {0x100, "FORCE_FLAT"},
    {0x200, "NOMULTIDEFS"},
    {0x400, "NOFIXPREBINDING"},
    {0x800, "PREBINDABLE"},
    {0x1000, "ALLMODSBOUND"},
    {0x2000, "SUBSECTIONS_VIA_SYMBOLS"},
    {0x4000, "CANONICAL"},
    {0x8000, "WEAK_DEFINES"},
    {0x10000, "BINDS_TO_WEAK"},
    {0x20000, "ALLOW_STACK_EXECUTION"},
    {0x40000, "ROOT_SAFE"},
    {0x80000, "SETUID_SAFE"},
    {0x100000, "NO_REEXPORTED_DYLIBS"},
    {0x200000, "PIE"},
    {0x400000, "DEAD_STRIPPABLE_DYLIB"},
    {0x800000, "HAS_TLV_DESCRIPTORS"},
    {0x1000000, "NO_HEAP_EXECUTION"},
    {0x02000000, "APP_EXTENSION_SAFE"},
    {0x04000000, "NLIST_OUTOFSYNC_WITH_DYLDINFO"},
    {0x08000000, "SIM_SUPPORT"},
};

XBinary::XIDSTRING _TABLE_XMACH_LoadCommandTypes[] = {
    {0x1, "SEGMENT"},
    {0x2, "SYMTAB"},
    {0x3, "SYMSEG"},
    {0x4, "THREAD"},
    {0x5, "UNIXTHREAD"},
    {0x6, "LOADFVMLIB"},
    {0x7, "IDFVMLIB"},
    {0x8, "IDENT"},
    {0x9, "FVMFILE"},
    {0xa, "PREPAGE"},
    {0xb, "DYSYMTAB"},
    {0xc, "LOAD_DYLIB"},
    {0xd, "ID_DYLIB"},
    {0xe, "LOAD_DYLINKER"},
    {0xf, "ID_DYLINKER"},
    {0x10, "PREBOUND_DYLIB"},
    {0x11, "ROUTINES"},
    {0x12, "SUB_FRAMEWORK"},
    {0x13, "SUB_UMBRELLA"},
    {0x14, "SUB_CLIENT"},
    {0x15, "SUB_LIBRARY"},
    {0x16, "TWOLEVEL_HINTS"},
    {0x17, "PREBIND_CKSUM"},
    {0x80000018, "LOAD_WEAK_DYLIB"},
    {0x19, "SEGMENT_64"},
    {0x1a, "ROUTINES_64"},
    {0x1b, "UUID"},
    {0x8000001c, "RPATH"},
    {0x1d, "CODE_SIGNATURE"},
    {0x1e, "SEGMENT_SPLIT_INFO"},
    {0x8000001f, "REEXPORT_DYLIB"},
    {0x20, "LAZY_LOAD_DYLIB"},
    {0x21, "ENCRYPTION_INFO"},
    {0x22, "DYLD_INFO"},
    {0x80000022, "DYLD_INFO_ONLY"},
    {0x80000023, "LOAD_UPWARD_DYLIB"},
    {0x24, "VERSION_MIN_MACOSX"},
    {0x25, "VERSION_MIN_IPHONEOS"},
    {0x26, "FUNCTION_STARTS"},
    {0x27, "DYLD_ENVIRONMENT"},
    {0x80000028, "MAIN"},
    {0x29, "DATA_IN_CODE"},
    {0x2A, "SOURCE_VERSION"},
    {0x2B, "DYLIB_CODE_SIGN_DRS"},
    {0x2C, "ENCRYPTION_INFO_64"},
    {0x2D, "LINKER_OPTION"},
    {0x2E, "LINKER_OPTIMIZATION_HINT"},
    {0x2F, "VERSION_MIN_TVOS"},
    {0x30, "VERSION_MIN_WATCHOS"},
    {0x31, "NOTE"},
    {0x32, "BUILD_VERSION"},
    {0x80000033, "DYLD_EXPORTS_TRIE"},
    {0x80000034, "DYLD_CHAINED_FIXUPS"},
    {0x80000035, "FILESET_ENTRY"},
    {0x36, "ATOM_INFO"},
};

XBinary::XIDSTRING _TABLE_XMACH_VMProtections[] = {
    {0x1, "READ"},
    {0x2, "WRITE"},
    {0x4, "EXECUTE"},
};

XBinary::XIDSTRING _TABLE_XMACH_SectionFlagsTypes[] = {
    {0x00, "REGULAR"},
    {0x01, "ZEROFILL"},
    {0x02, "CSTRING_LITERALS"},
    {0x03, "4BYTE_LITERALS"},
    {0x04, "8BYTE_LITERALS"},
    {0x05, "LITERAL_POINTERS"},
    {0x06, "NON_LAZY_SYMBOL_POINTERS"},
    {0x07, "LAZY_SYMBOL_POINTERS"},
    {0x08, "SYMBOL_STUBS"},
    {0x09, "MOD_INIT_FUNC_POINTERS"},
    {0x0A, "MOD_TERM_FUNC_POINTERS"},
    {0x0B, "COALESCED"},
    {0x0C, "GB_ZEROFILL"},
    {0x0D, "INTERPOSING"},
    {0x0E, "16BYTE_LITERALS"},
    {0x0F, "DTRACE_DOF"},
    {0x10, "LAZY_DYLIB_SYMBOL_POINTERS"},
    {0x11, "THREAD_LOCAL_REGULAR"},
    {0x12, "THREAD_LOCAL_ZEROFILL"},
    {0x13, "THREAD_LOCAL_VARIABLES"},
    {0x14, "THREAD_LOCAL_VARIABLE_POINTERS"},
    {0x15, "THREAD_LOCAL_INIT_FUNCTION_POINTERS"},
    {0x16, "INIT_FUNC_OFFSETS"},
};

XBinary::XIDSTRING _TABLE_XMACH_SectionAttributesUsr[] = {
    {0x02000000, "DEBUG"},  {0x04000000, "SELF_MODIFYING_CODE"}, {0x08000000, "LIVE_SUPPORT"}, {0x10000000, "NO_DEAD_STRIP"}, {0x20000000, "STRIP_STATIC_SYMS"},
    {0x40000000, "NO_TOC"}, {0x80000000, "PURE_INSTRUCTIONS"},
};

XBinary::XIDSTRING _TABLE_XMACH_SectionAttributesSys[] = {
    {0x00000100, "LOC_RELOC"},
    {0x00000200, "EXT_RELOC"},
    {0x00000400, "SOME_INSTRUCTIONS"},
};

XBinary::XIDSTRING _TABLE_XMACH_SectionAttributes[] = {
    {0x00000100, "LOC_RELOC"},    {0x00000200, "EXT_RELOC"},     {0x00000400, "SOME_INSTRUCTIONS"}, {0x02000000, "DEBUG"},  {0x04000000, "SELF_MODIFYING_CODE"},
    {0x08000000, "LIVE_SUPPORT"}, {0x10000000, "NO_DEAD_STRIP"}, {0x20000000, "STRIP_STATIC_SYMS"}, {0x40000000, "NO_TOC"}, {0x80000000, "PURE_INSTRUCTIONS"},
};

XBinary::XIDSTRING _TABLE_XMACH_DICEKinds[] = {
    {0x00000001, "DATA"}, {0x00000002, "JUMP_TABLE8"}, {0x00000003, "JUMP_TABLE16"}, {0x00000004, "JUMP_TABLE32"}, {0x00000005, "ABS_JUMP_TABLE32"},
};

XBinary::XIDSTRING _TABLE_XMACH_Platforms[] = {
    {0, "UNKNOWN"},
    {0xFFFFFFFF, "ANY"},
    {1, "MACOS"},
    {2, "IOS"},
    {3, "TVOS"},
    {4, "WATCHOS"},
    {5, "BRIDGEOS"},
    {6, "MACCATALYST"},
    {7, "IOSSIMULATOR"},
    {8, "TVOSSIMULATOR"},
    {9, "WATCHOSSIMULATOR"},
    {10, "DRIVERKIT"},
    {11, "VISIONOS"},
    {12, "VISIONOSSIMULATOR"},
    {13, "FIRMWARE"},
    {14, "SEPOS"},
};

XBinary::XIDSTRING _TABLE_XMACH_BuildTools[] = {
    {1, "CLANG"},
    {2, "SWIFT"},
    {3, "LD"},
};

XBinary::XIDSTRING _TABLE_XMACH_DyldChainedImports[] = {
    {1, "IMPORT"},
    {2, "IMPORT_ADDEND"},
    {3, "IMPORT_ADDEND64"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesVAX[] = {
    {0, "VAX_ALL"}, {1, "VAX780"},  {2, "VAX785"},  {3, "VAX750"},   {4, "VAX730"},   {5, "UVAXI"},    {6, "UVAXII"},
    {7, "VAX8200"}, {8, "VAX8500"}, {9, "VAX8600"}, {10, "VAX8650"}, {11, "VAX8800"}, {12, "UVAXIII"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesROMP[] = {
    {0, "RT_ALL"},
    {1, "RT_PC"},
    {2, "RT_APC"},
    {3, "RT_135"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesNS32[] = {
    {0, "MMAX_ALL"}, {1, "MMAX_DPC"}, {2, "SQT"}, {3, "MMAX_APC_FPU"}, {4, "MMAX_APC_FPA"}, {5, "MMAX_XPC"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesI386[] = {
    {3, "386_ALL"},
    {0x80000003, "X86_64_ALL"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesMIPS[] = {
    {0, "MIPS_ALL"}, {1, "MIPS_R2300"}, {2, "MIPS_R2600"}, {3, "MIPS_R2800"}, {4, "MIPS_R2000a"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesMC680x0[] = {
    {1, "MC68030"},
    {2, "MC68040"},
    {3, "MC68030_ONLY"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesHPPA[] = {
    {0, "HPPA_7100"},
    {1, "HPPA_7100LC"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesARM[] = {
    {0, "ARM_ALL"}, {1, "ARM_A500_ARCH"}, {2, "ARM_A500"}, {3, "ARM_A440"}, {4, "ARM_M4"},   {5, "ARM_V4T"},  {6, "ARM_V6"},    {7, "ARM_V5TEJ"},       {8, "ARM_XSCALE"},
    {9, "ARM_V7"},  {10, "ARM_V7F"},      {11, "ARM_V7S"}, {12, "ARM_V7K"}, {14, "ARM_V6M"}, {15, "ARM_V7M"}, {16, "ARM_V7EM"}, {0x80000002, "ARM64E"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesMC88000[] = {
    {0, "MC88000_ALL"},
    {1, "MC88100"},
    {2, "MC88110"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesMC98000[] = {
    {0, "MC98000_ALL"},
    {1, "MC98601"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesI860[] = {
    {0, "I860_ALL"},
    {1, "I860_860"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesRS6000[] = {
    {0, "RS6000_ALL"},
    {1, "RS6000"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesSPARC[] = {
    {0, "SPARC_ALL"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesPOWERPC[] = {
    {0, "POWERPC_ALL"},  {1, "POWERPC_601"}, {2, "POWERPC_602"}, {3, "POWERPC_603"},   {4, "POWERPC_603e"},  {5, "POWERPC_603ev"}, {6, "POWERPC_604"},
    {7, "POWERPC_604e"}, {8, "POWERPC_620"}, {9, "POWERPC_750"}, {10, "POWERPC_7400"}, {11, "POWERPC_7450"}, {100, "POWERPC_970"},
};

XBinary::XIDSTRING _TABLE_XMACH_CpuSubTypesVEO[] = {
    {1, "VEO_1"},
    {2, "VEO_2"},
    {3, "VEO_3"},
    {4, "VEO_4"},
};

// Xcode Toolchain Version History Table (1.0-2.x, Before iOS Support)
// Source: https://en.wikipedia.org/wiki/Xcode (Retrieved: January 2026)
// Fields: {sVersion, sGccVersion, sGdbVersion}
static const XMACH::XCODE_TOOLCHAIN_RECORD_1 _TABLE_XCODE_TOOLCHAINS_1[] = {
    // Xcode 1.x (GCC 3.3 era)
    {"1.0", "3.3", "5.3"},
    {"1.5", "3.3", "6.1"},
    // Xcode 2.x (GCC 4.0 era, before iOS support)
    {"2.0", "4.0", "6.1"},
    {"2.1", "4.0", "6.1"},
    {"2.2", "4.0.1", "6.3"},
    {"2.2.1", "4.0.1", "6.3"},
    {"2.3", "4.0.1", "6.3"},
    {"2.4", "4.0.1", "6.3"},
    {"2.4.1", "4.0.1", "6.3"},
    {"2.5", "4.0.1", "6.3"},
};

// Xcode Toolchain Version History Table (3.0-4.x, GCC to LLVM Transition)
// Source: https://en.wikipedia.org/wiki/Xcode (Retrieved: January 2026)
// Fields: {sVersion, sCctools, sLd64, sGcc40, sGcc42, sLLVMGcc42, sLLVM, sAppleLLVMClang}
static const XMACH::XCODE_TOOLCHAIN_RECORD_3 _TABLE_XCODE_TOOLCHAINS_3[] = {
    // Xcode 3.x (GCC 4.0/4.2 + early LLVM-GCC and Clang introduction)
    {"3.0", "", "", "4.0.1", "", "", "", ""},
    {"3.1", "", "", "4.0.1", "4.2", "4.2", "", ""},
    {"3.1.1", "", "", "4.0.1", "4.2", "4.2", "", ""},
    {"3.1.2", "", "", "4.0.1", "4.2", "4.2", "", ""},
    {"3.1.3", "", "", "4.0.1", "4.2", "4.2", "", ""},
    {"3.1.4", "", "", "", "4.2.1", "4.2", "", ""},
    {"3.2", "", "", "", "4.2.1", "4.2", "", "1.0.1"},
    {"3.2.1", "", "", "", "4.2.1", "4.2", "", "1.0.2"},
    {"3.2.2", "", "", "", "4.2.1", "4.2", "", "1.0.2"},
    {"3.2.3", "", "", "", "4.2.1", "4.2", "", "1.5"},
    {"3.2.4", "", "", "", "4.2.1", "4.2", "", "1.6"},
    {"3.2.5", "", "", "", "4.2.1", "4.2", "", "1.7"},
    {"3.2.6", "806", "", "", "4.2.1", "4.2", "", "1.7"},
    // Xcode 4.x (Clang becomes default in 4.2, GCC removed in 4.6)
    {"4.0", "807", "97.17", "", "4.2.1", "4.2.1", "2.9svn", "2.0"},
    {"4.0.1", "807", "97.17", "", "4.2.1", "4.2.1", "2.9svn", "2.0"},
    {"4.1", "808", "127.2", "", "4.2.1", "4.2.1", "3.0svn", "2.1"},
    {"4.2", "822", "128.2", "", "", "4.2.1", "3.0svn", "3.0"},
    {"4.2.1", "822", "128.2", "", "", "4.2.1", "3.0svn", "3.0"},
    {"4.3", "822", "128.2", "", "", "4.2.1", "3.1svn", "3.1"},
    {"4.3.1", "822", "128.2", "", "", "4.2.1", "3.1svn", "3.1"},
    {"4.3.2", "822", "128.2", "", "", "4.2.1", "3.1svn", "3.1"},
    {"4.3.3", "822", "128.2", "", "", "4.2.1", "3.1svn", "3.1"},
    {"4.4", "829", "133.3", "", "", "", "3.1svn", "4.0"},
    {"4.4.1", "829", "133.3", "", "", "", "3.1svn", "4.0"},
    {"4.5", "839", "134.9", "", "", "", "3.1svn", "4.1"},
    {"4.5.1", "839", "134.9", "", "", "", "3.1svn", "4.1"},
    {"4.5.2", "839", "134.9", "", "", "", "3.1svn", "4.1"},
    {"4.6", "845", "136", "", "", "", "3.2svn", "4.2"},
    {"4.6.1", "845", "136", "", "", "", "3.2svn", "4.2"},
    {"4.6.2", "845", "136", "", "", "", "3.2svn", "4.2"},
    {"4.6.3", "845", "136", "", "", "", "3.2svn", "4.2"},
};

// Xcode Toolchain Version History Table (5.0+, arm64 support onwards)
// Source: https://en.wikipedia.org/wiki/Xcode (Retrieved: January 2026)
static const XMACH::XCODE_TOOLCHAIN_RECORD_5 _TABLE_XCODE_TOOLCHAINS_5[] = {
    // Xcode 5.x
    {"5.0", "846.2.1", "224.1", "3.3svn", "5.0", ""},
    {"5.0.1", "846.2.1", "224.1", "3.3svn", "5.0", ""},
    {"5.0.2", "846.2.1", "224.1", "3.3svn", "5.0", ""},
    {"5.1", "855", "236.3", "3.4svn", "5.1", ""},
    {"5.1.1", "855", "236.3", "3.4svn", "5.1", ""},
    // Xcode 6.x
    {"6.0", "862", "241.9", "3.5svn", "6.0", "1.0"},
    {"6.0.1", "862", "241.9", "3.5svn", "6.0", "1.0"},
    {"6.1", "870", "242", "3.5svn", "6.0", "1.1"},
    {"6.1.1", "870", "242.2", "3.5svn", "6.0", "1.1"},
    {"6.2", "877.5", "253.3", "3.6.0svn", "6.0", "1.2"},
    {"6.3", "877.7", "253.3", "3.6.0svn", "6.1", "1.2"},
    {"6.3.1", "877.7", "253.3", "3.6.0svn", "6.1", "1.2"},
    {"6.3.2", "877.8", "253.3.1", "3.6.0svn", "6.1", "1.2"},
    {"6.4", "877.8", "253.3.1", "3.6.0svn", "6.1", "1.2"},
    // Xcode 7.x
    {"7.0", "878", "253.3", "3.7.0svn", "7.0.0", "2.0"},
    {"7.0.1", "878", "253.3", "3.7.0svn", "7.0.0", "2.0"},
    {"7.1", "879.1", "253.3", "3.7.0svn", "7.0.0", "2.1"},
    {"7.1.1", "879.1", "253.3", "3.7.0svn", "7.0.0", "2.1"},
    {"7.2", "880", "253.3", "3.7.0svn", "7.0.2", "2.1.1"},
    {"7.2.1", "880", "253.3", "3.7.0svn", "7.0.2", "2.1.1"},
    {"7.3", "880", "264.3.102", "3.8.0svn", "7.3.0", "2.2"},
    {"7.3.1", "880", "264.3.102", "3.8.0svn", "7.3.0", "2.2"},
    // Xcode 8.x
    {"8.0", "895", "274.2", "3.9.0", "8.0.0", "3.0"},
    {"8.1", "895", "274.2", "3.9.0", "8.0.0", "3.0.1"},
    {"8.2", "895", "274.2", "3.9.0", "8.0.0", "3.0.2"},
    {"8.2.1", "895", "274.2", "3.9.0", "8.0.0", "3.0.2"},
    {"8.3", "895", "274.2", "4.0.0", "8.1.0", "3.1"},
    {"8.3.1", "895", "274.2", "4.0.0", "8.1.0", "3.1"},
    {"8.3.2", "895", "274.2", "4.0.0", "8.1.0", "3.1"},
    {"8.3.3", "895", "274.2", "4.0.0", "8.1.0", "3.1"},
    // Xcode 9.x
    {"9.0", "895", "305", "5.0.0", "9.0.0", "4.0"},
    {"9.0.1", "895", "305", "5.0.0", "9.0.0", "4.0"},
    {"9.1", "895", "305", "5.0.0", "9.0.0", "4.0.2"},
    {"9.2", "895", "305", "5.0.0", "9.0.0", "4.0.3"},
    {"9.3", "895", "305", "6.0.0", "9.1.0", "4.1"},
    {"9.3.1", "895", "305", "6.0.0", "9.1.0", "4.1"},
    {"9.4", "895", "305", "6.0.1", "9.1.0", "4.1.2"},
    {"9.4.1", "895", "305", "6.0.1", "9.1.0", "4.1.2"},
    // Xcode 10.x
    {"10.0", "895", "409.12", "6.0.1", "10.0.0", "4.2"},
    {"10.1", "895", "409.12", "7.0.0", "10.0.0", "4.2.1"},
    {"10.2", "921", "450.3", "8.0.0", "10.0.1", "5.0"},
    {"10.2.1", "921", "450.3", "8.0.0", "10.0.1", "5.0"},
    {"10.3", "921", "450.3", "8.1.0", "10.0.1", "5.0.1"},
    // Xcode 11.x
    {"11.0", "949.0.1", "530", "9.0.0", "11.0.0", "5.1"},
    {"11.1", "949.0.1", "530", "9.0.0", "11.0.0", "5.1"},
    {"11.2", "949.0.1", "530", "9.0.0", "11.0.0", "5.1"},
    {"11.2.1", "949.0.1", "530", "9.0.0", "11.0.0", "5.1.2"},
    {"11.3", "949.0.1", "530", "9.0.0", "11.0.0", "5.1.3"},
    {"11.3.1", "949.0.1", "530", "9.0.0", "11.0.0", "5.1.3"},
    {"11.4", "949.0.1", "530", "10.0.0", "11.0.3", "5.2"},
    {"11.4.1", "949.0.1", "530", "10.0.0", "11.0.3", "5.2.2"},
    {"11.5", "949.0.1", "530", "10.0.1", "11.0.3", "5.2.4"},
    {"11.6", "976.2", "609.8", "11.0.3", "11.0.3", "5.2.4"},
    {"11.7", "976.2", "609.8", "11.0.3", "11.0.3", "5.2.4"},
    // Xcode 12.x
    {"12.0", "976.2", "609.8", "11.0.3", "12.0.0", "5.3"},
    {"12.0.1", "976.2", "609.8", "11.0.3", "12.0.0", "5.3"},
    {"12.1", "976.2", "609.8", "11.0.3", "12.0.0", "5.3"},
    {"12.1.1", "976.2", "609.8", "11.0.3", "12.0.0", "5.3.1"},
    {"12.2", "976.2", "609.8", "11.0.3", "12.0.0", "5.3.1"},
    {"12.3", "986", "650.9", "11.1.0", "12.0.0", "5.3.2"},
    {"12.4", "986", "650.9", "11.1.0", "12.0.0", "5.3.2"},
    {"12.5", "1000.11", "711.2", "12.0.0", "12.0.5", "5.4"},
    {"12.5.1", "1000.11", "711.2", "12.0.5", "12.0.5", "5.4.2"},
    // Xcode 13.x
    {"13.0", "1000.11", "711.2", "13.0.0", "13.0.0", "5.5"},
    {"13.1", "1000.11", "711.2", "13.0.0", "13.0.0", "5.5.1"},
    {"13.2", "1000.11", "711.2", "13.0.0", "13.0.0", "5.5.2"},
    {"13.2.1", "1000.11", "711.2", "13.0.0", "13.0.0", "5.5.2"},
    {"13.3", "1010.6", "762.9", "13.1.6", "13.1.6", "5.6"},
    {"13.3.1", "1010.6", "762.9", "13.1.6", "13.1.6", "5.6"},
    {"13.4", "1010.6", "762.9", "14.0.3", "13.1.6", "5.6.1"},
    {"13.4.1", "1010.6", "762.9", "14.0.3", "13.1.6", "5.6.1"},
    // Xcode 14.x
    {"14.0", "1010.6", "819.6", "14.0.3", "14.0.0", "5.7"},
    {"14.0.1", "1010.6", "819.6", "14.0.3", "14.0.0", "5.7"},
    {"14.1", "1010.6", "819.6", "14.0.6", "14.0.0", "5.7.1"},
    {"14.2", "1010.6", "857.1", "15.0.0", "14.0.0", "5.7.2"},
    {"14.3", "1010.6", "857.1", "15.0.0", "14.0.3", "5.8"},
    {"14.3.1", "1010.6", "857.1", "15.0.0", "14.0.3", "5.8.1"},
    // Xcode 15.x
    {"15.0", "1010.6", "907.1", "16.0.6", "15.0.0", "5.9"},
    {"15.0.1", "1010.6", "907.1", "16.0.6", "15.0.0", "5.9"},
    {"15.1", "1010.6", "907.1", "16.0.6", "15.0.0", "5.9.2"},
    {"15.2", "1010.6", "907.1", "17.0.6", "15.0.0", "5.9.2"},
    {"15.3", "1010.6", "1022.1", "17.0.6", "15.0.0", "5.10"},
    {"15.4", "1010.6", "1022.1", "17.0.6", "15.0.0", "5.10"},
    // Xcode 16.x
    {"16.0", "1010.6", "1010.2", "18.1.8", "16.0.0", "6.0"},
    {"16.1", "1010.6", "1010.2", "18.1.8", "16.0.0", "6.0.2"},
    {"16.2", "1010.6", "1010.2", "18.1.8", "16.0.0", "6.0.3"},
    {"16.3", "1010.6", "1010.2", "19.1.2", "16.0.0", "6.1"},
    {"16.4", "1010.6", "1010.2", "19.1.5", "16.0.0", "6.1.2"},
    // Xcode 26.x
    {"26.0", "1030.6.3", "1221.4", "19.1.5", "17.0.0", "6.2"},
    {"26.0.1", "1030.6.3", "1221.4", "19.1.5", "17.0.0", "6.2"},
    {"26.1", "1030.6.3", "1230.1", "19.1.5", "17.0.0", "6.2.1"},
    {"26.1.1", "1030.6.3", "1230.1", "19.1.5", "17.0.0", "6.2.1"},
    {"26.2", "1030.6.3", "1230.1", "19.1.5", "17.0.0", "6.2.3"},
};

// NSFoundation Version to macOS Version Mapping Table
// Sources:
// - https://developer.apple.com/documentation/foundation/nsfoundationversionnumber10_1
// Fields: {nMajor, nMinor, nPatch, sMacOSVersion}
// Note: Each entry represents the UPPER BOUND (exclusive) for the macOS version
static const XMACH::FOUNDATION_VERSION_RECORD _TABLE_FOUNDATION_VERSIONS[] = {
    {425, 0, 0, "10.0.0"},   {462, 0, 0, "10.1.0"},    {462, 70, 0, "10.2.0"},   {500, 0, 0, "10.2.7"},    {500, 30, 0, "10.3.0"},  {500, 54, 0, "10.3.2"},
    {500, 56, 0, "10.3.3"},  {500, 58, 0, "10.3.4"},   {567, 0, 0, "10.3.9"},    {567, 12, 0, "10.4.0"},   {567, 21, 0, "10.4.2"},  {567, 25, 0, "10.4.4"},
    {567, 26, 0, "10.4.5"},  {567, 27, 0, "10.4.6"},   {567, 28, 0, "10.4.7"},   {567, 29, 0, "10.4.8"},   {567, 36, 0, "10.4.9"},  {677, 0, 0, "10.4.11"},
    {677, 10, 0, "10.5.0"},  {677, 15, 0, "10.5.1"},   {677, 19, 0, "10.5.2"},   {677, 21, 0, "10.5.3"},   {677, 22, 0, "10.5.5"},  {677, 24, 0, "10.5.6"},
    {677, 26, 0, "10.5.7"},  {751, 0, 0, "10.5.8"},    {751, 14, 0, "10.6.0"},   {751, 21, 0, "10.6.2"},   {751, 29, 0, "10.6.3"},  {751, 42, 0, "10.6.4"},
    {751, 53, 0, "10.6.5"},  {751, 62, 0, "10.6.6"},   {751, 63, 0, "10.6.7"},   {833, 10, 0, "10.6.8"},   {833, 20, 0, "10.7.0"},  {833, 24, 0, "10.7.1"},
    {833, 25, 0, "10.7.2"},  {945, 0, 0, "10.7.4"},    {945, 11, 0, "10.8.0"},   {945, 16, 0, "10.8.2"},   {945, 18, 0, "10.8.3"},  {1056, 0, 0, "10.8.4"},
    {1056, 13, 0, "10.9.0"}, {1151, 16, 0, "10.9.2"},  {1152, 14, 0, "10.10.0"}, {1153, 20, 0, "10.10.2"}, {1154, 0, 0, "10.10.3"}, {1199, 0, 0, "10.10.5"},
    {1252, 0, 0, "10.10.5"}, {1255, 10, 0, "10.11.0"}, {1256, 10, 0, "10.11.1"}, {1258, 0, 0, "10.11.3"},  {1299, 0, 0, "10.11.4"}, {1400, 10, 0, "10.11.4"},
};

// NSFoundation Version to iOS Version Mapping Table
// Sources:
// - https://developer.apple.com/documentation/foundation/nsfoundationversionnumber (iOS constants)
// Fields: {nMajor, nMinor, nPatch, siOSVersion}
// Note: Each entry represents the UPPER BOUND (exclusive) for the iOS version
static const XMACH::IOS_FOUNDATION_VERSION_RECORD _TABLE_IOS_FOUNDATION_VERSIONS[] = {
    {678, 24, 0, "1.0.0"},  {678, 26, 0, "2.0.0"},  {678, 29, 0, "2.1.0"},  {678, 47, 0, "2.2.0"},  {678, 51, 0, "3.0.0"}, {678, 60, 0, "3.1.0"},
    {751, 32, 0, "3.2.0"},  {751, 37, 0, "4.0.0"},  {751, 49, 0, "4.1.0"},  {881, 0, 0, "4.2.0"},   {890, 10, 0, "5.0.0"}, {992, 0, 0, "5.1.0"},
    {993, 0, 0, "6.0.0"},   {1047, 20, 0, "6.1.0"}, {1047, 25, 0, "7.0.0"}, {1140, 11, 0, "7.1.0"}, {1141, 1, 0, "8.0.0"}, {1142, 14, 0, "8.1.0"},
    {1144, 17, 0, "8.2.0"}, {1145, 15, 0, "8.3.0"}, {1144, 50, 0, "8.4.0"}, {1200, 0, 0, "8.4.1"},  {1240, 1, 0, "9.0.0"}, {1241, 14, 0, "9.1.0"},
    {1242, 12, 0, "9.2.0"}, {1242, 13, 0, "9.3.0"}, {1280, 25, 0, "9.4.0"}, {1300, 0, 0, "9.4.0"},
};

QString XMACH::getSDKVersionFromFoundation(quint32 nFoundationVersion, XBinary::OSNAME osName)
{
    QString sResult;

    if ((osName == XBinary::OSNAME_MACOS) || (osName == XBinary::OSNAME_OS_X) || (osName == XBinary::OSNAME_MAC_OS_X)) {
        qint32 nNumberOfRecords = sizeof(_TABLE_FOUNDATION_VERSIONS) / sizeof(FOUNDATION_VERSION_RECORD);

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            quint32 nThreshold = (_TABLE_FOUNDATION_VERSIONS[i].nMajor << 16) | (_TABLE_FOUNDATION_VERSIONS[i].nMinor << 8) | _TABLE_FOUNDATION_VERSIONS[i].nPatch;

            if (nFoundationVersion < nThreshold) {
                sResult = _TABLE_FOUNDATION_VERSIONS[i].sMacOSVersion;
                break;
            }
        }
    } else if ((osName == XBinary::OSNAME_IPHONEOS) || (osName == XBinary::OSNAME_IOS) || (osName == XBinary::OSNAME_IPADOS)) {
        qint32 nNumberOfRecords = sizeof(_TABLE_IOS_FOUNDATION_VERSIONS) / sizeof(IOS_FOUNDATION_VERSION_RECORD);

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            quint32 nThreshold =
                (_TABLE_IOS_FOUNDATION_VERSIONS[i].nMajor << 16) | (_TABLE_IOS_FOUNDATION_VERSIONS[i].nMinor << 8) | _TABLE_IOS_FOUNDATION_VERSIONS[i].nPatch;

            if (nFoundationVersion < nThreshold) {
                sResult = _TABLE_IOS_FOUNDATION_VERSIONS[i].siOSVersion;
                break;
            }
        }
    }

    return sResult;
}

XBinary::OSNAME XMACH::getExactOSName(XBinary::OSNAME osName, const QString &sVersion)
{
    XBinary::OSNAME result = osName;

    // macOS/OS X naming evolution based on version
    if ((osName == XBinary::OSNAME_MACOS) || (osName == XBinary::OSNAME_OS_X) || (osName == XBinary::OSNAME_MAC_OS_X)) {
        qint32 nMajor = 0;
        qint32 nMinor = 0;

        QStringList listParts = sVersion.split(".");
        if (listParts.count() >= 2) {
            nMajor = listParts.at(0).toInt();
            nMinor = listParts.at(1).toInt();
        }

        // macOS naming history:
        // 10.0 - 10.7: Mac OS X
        // 10.8 - 10.11: OS X
        // 10.12+: macOS
        if (nMajor == 10) {
            if (nMinor <= 7) {
                result = XBinary::OSNAME_MAC_OS_X;  // Mac OS X (10.0 - 10.7)
            } else if (nMinor <= 11) {
                result = XBinary::OSNAME_OS_X;  // OS X (10.8 - 10.11)
            } else {
                result = XBinary::OSNAME_MACOS;  // macOS (10.12+)
            }
        } else if (nMajor >= 11) {
            result = XBinary::OSNAME_MACOS;  // macOS 11+
        }
    }
    // iOS naming evolution based on version
    else if ((osName == XBinary::OSNAME_IPHONEOS) || (osName == XBinary::OSNAME_IOS) || (osName == XBinary::OSNAME_IPADOS)) {
        qint32 nMajor = 0;

        QStringList listParts = sVersion.split(".");
        if (listParts.count() >= 1) {
            nMajor = listParts.at(0).toInt();
        }

        // iOS naming history:
        // 1.0 - 3.x: iPhone OS
        // 4.0+: iOS
        // 13.0+ (iPad only): iPadOS
        if (nMajor <= 3) {
            result = XBinary::OSNAME_IPHONEOS;  // iPhone OS (1.0 - 3.x)
        } else if (nMajor >= 13) {
            // Note: Cannot distinguish between iOS and iPadOS from version alone
            // Keep the original osName if it was already IPADOS
            if (osName == XBinary::OSNAME_IPADOS) {
                result = XBinary::OSNAME_IPADOS;
            } else {
                result = XBinary::OSNAME_IOS;  // iOS 4.0+
            }
        } else {
            result = XBinary::OSNAME_IOS;  // iOS 4.0 - 12.x
        }
    }

    return result;
}

// Xcode Version History Table (1.0+, Complete History)
// Source: https://en.wikipedia.org/wiki/Xcode (Retrieved: January 2026)
static const XMACH::XCODE_VERSION_RECORD _TABLE_XCODE_VERSIONS[] = {
    // Xcode 1.x (Initial Release)
    {"1.0", "2003-10-23", "10.3", "10.3", "", "", "", ""},
    {"1.5", "2004-12-01", "10.3.5", "10.3.7", "", "", "", ""},
    // Xcode 2.x (Before iOS support)
    {"2.0", "2005-04-29", "10.4", "10.4", "", "", "", ""},
    {"2.1", "2005-06-06", "10.4", "10.4.1", "", "", "", ""},
    {"2.2", "2005-11-10", "10.4.3", "10.4.3", "", "", "", ""},
    {"2.2.1", "2006-01-10", "10.4.3", "10.4.3", "", "", "", ""},
    {"2.3", "2006-05-23", "10.4.6", "10.4.6", "", "", "", ""},
    {"2.4", "2006-08-07", "10.4.7", "10.4.7", "", "", "", ""},
    {"2.4.1", "2006-09-29", "10.4.8", "10.4.8", "", "", "", ""},
    {"2.5", "2007-10-26", "10.4.10", "10.4.10", "", "", "", ""},
    // Xcode 3.x
    {"3.0", "2007-10-26", "10.5", "10.5", "", "", "", ""},
    {"3.1", "2008-07-11", "10.5.3", "10.5.4", "2.0", "", "", ""},
    {"3.1.1", "2008-09-12", "10.5.3", "10.5.5", "2.1", "", "", ""},
    {"3.1.2", "2009-01-27", "10.5.5", "10.5.6", "2.2.1", "", "", ""},
    {"3.1.3", "2009-06-17", "10.5.7", "10.5.7", "3.0", "", "", ""},
    {"3.1.4", "2009-09-09", "10.5.7", "10.5.8", "3.1", "", "", ""},
    {"3.2", "2009-08-28", "10.6", "10.6", "3.0", "", "", ""},
    {"3.2.1", "2009-12-07", "10.6.2", "10.6.2", "3.1.2", "", "", ""},
    {"3.2.2", "2010-04-08", "10.6.2", "10.6.2", "3.2", "", "", ""},
    {"3.2.3", "2010-06-21", "10.6.4", "10.6.4", "4.0", "", "", ""},
    {"3.2.4", "2010-09-08", "10.6.4", "10.6.4", "4.1", "", "", ""},
    {"3.2.5", "2010-11-22", "10.6.4", "10.6.5", "4.2", "", "", ""},
    {"3.2.6", "2011-03-09", "10.6.6", "10.6.7", "4.3", "", "", ""},
    // Xcode 4.x
    {"4.0", "2011-03-09", "10.6.6", "10.6.7", "4.3", "", "", ""},
    {"4.0.1", "2011-04-06", "10.6.6", "10.6.7", "4.3", "", "", ""},
    {"4.1", "2011-07-20", "10.7", "10.7", "5.0", "", "", ""},
    {"4.2", "2011-10-12", "10.6.8", "10.7.2", "5.0", "", "", ""},
    {"4.2.1", "2011-11-18", "10.6.8", "10.7.2", "5.0", "", "", ""},
    {"4.3", "2012-02-16", "10.7.3", "10.7.3", "5.1", "", "", ""},
    {"4.3.1", "2012-03-07", "10.7.3", "10.7.3", "5.1", "", "", ""},
    {"4.3.2", "2012-03-22", "10.7.3", "10.7.3", "5.1", "", "", ""},
    {"4.3.3", "2012-05-09", "10.7.3", "10.7.4", "5.1", "", "", ""},
    {"4.4", "2012-07-25", "10.7.4", "10.8", "6.0", "", "", ""},
    {"4.4.1", "2012-08-07", "10.7.4", "10.8", "6.0", "", "", ""},
    {"4.5", "2012-09-19", "10.7.4", "10.8", "6.0", "", "", ""},
    {"4.5.1", "2012-10-03", "10.7.4", "10.8", "6.0", "", "", ""},
    {"4.5.2", "2012-11-01", "10.7.4", "10.8", "6.0", "", "", ""},
    {"4.6", "2013-01-28", "10.7.4", "10.8", "6.1", "", "", ""},
    {"4.6.1", "2013-03-14", "10.7.4", "10.8", "6.1", "", "", ""},
    {"4.6.2", "2013-04-15", "10.7.4", "10.8", "6.1", "", "", ""},
    {"4.6.3", "2013-06-13", "10.7.4", "10.8", "6.1", "", "", ""},
    // Xcode 5.x (arm64 support)
    {"5.0", "2013-09-18", "10.8.4", "10.8.5", "7.0", "", "", ""},
    {"5.0.1", "2013-10-22", "10.8.4", "10.9", "7.0", "", "", ""},
    {"5.0.2", "2013-11-11", "10.8.4", "10.9", "7.0", "", "", ""},
    {"5.1", "2014-03-10", "10.8.4", "10.9.2", "7.1", "", "", ""},
    {"5.1.1", "2014-04-10", "10.8.4", "10.9.2", "7.1", "", "", ""},
    // Xcode 6.x
    {"6.0", "2014-09-17", "10.9.3", "10.10", "8.0", "", "", ""},
    {"6.0.1", "2014-09-17", "10.9.4", "10.10", "8.0", "", "", ""},
    {"6.1", "2014-10-16", "10.9.4", "10.10.1", "8.1", "", "", ""},
    {"6.1.1", "2014-12-02", "10.9.5", "10.10.1", "8.1", "", "", ""},
    {"6.2", "2015-03-09", "10.9.5", "10.10.2", "8.2", "1.0", "", ""},
    {"6.3", "2015-04-08", "10.10.2", "10.10.3", "8.3", "1.0", "", ""},
    {"6.3.1", "2015-04-21", "10.10.2", "10.10.3", "8.3", "1.0", "", ""},
    {"6.3.2", "2015-05-18", "10.10.2", "10.10.3", "8.3", "1.0", "", ""},
    {"6.4", "2015-06-30", "10.10.4", "10.10.4", "8.4", "1.0.1", "", ""},
    // Xcode 7.x (Free On-Device Development introduced)
    {"7.0", "2015-09-16", "10.10.4", "10.11", "9.0", "2.0", "9.0", ""},
    {"7.0.1", "2015-09-28", "10.10.4", "10.11", "9.0", "2.0", "9.0", ""},
    {"7.1", "2015-10-21", "10.10.5", "10.11", "9.1", "2.0", "9.0", ""},
    {"7.1.1", "2015-11-09", "10.10.5", "10.11.1", "9.1", "2.0.1", "9.0.1", ""},
    {"7.2", "2015-12-08", "10.10.5", "10.11.2", "9.2", "2.1", "9.1", ""},
    {"7.2.1", "2016-01-19", "10.10.5", "10.11.2", "9.2", "2.1", "9.1", ""},
    {"7.3", "2016-03-21", "10.11", "10.11.4", "9.3", "2.2", "9.2", ""},
    {"7.3.1", "2016-05-03", "10.11", "10.11.4", "9.3", "2.2", "9.2", ""},
    // Xcode 8.x
    {"8.0", "2016-09-13", "10.11.5", "10.12", "10.0", "3.0", "10.0", ""},
    {"8.1", "2016-10-27", "10.11.5", "10.12.1", "10.1", "3.1", "10.0.1", ""},
    {"8.2", "2016-12-12", "10.11.5", "10.12.2", "10.2", "3.1.1", "10.1", ""},
    {"8.2.1", "2017-01-03", "10.11.5", "10.12.2", "10.2", "3.1.1", "10.1", ""},
    {"8.3", "2017-03-27", "10.12.0", "10.12.4", "10.3", "3.2", "10.2", ""},
    {"8.3.1", "2017-04-06", "10.12.0", "10.12.4", "10.3", "3.2", "10.2", ""},
    {"8.3.2", "2017-04-18", "10.12.0", "10.12.4", "10.3.1", "3.2", "10.2", ""},
    {"8.3.3", "2017-06-05", "10.12.0", "10.12.4", "10.3.1", "3.2", "10.2", ""},
    // Xcode 9.x
    {"9.0", "2017-09-19", "10.12.6", "10.13", "11.0", "4.0", "11.0", ""},
    {"9.0.1", "2017-10-16", "10.12.6", "10.13", "11.0.1", "4.0", "11.0.1", ""},
    {"9.1", "2017-10-30", "10.12.6", "10.13.1", "11.1", "4.1", "11.1", ""},
    {"9.2", "2017-12-04", "10.12.6", "10.13.2", "11.2", "4.2", "11.2", ""},
    {"9.3", "2018-03-29", "10.13.2", "10.13.4", "11.3", "4.3", "11.3", ""},
    {"9.3.1", "2018-05-10", "10.13.2", "10.13.4", "11.3.1", "4.3", "11.3", ""},
    {"9.4", "2018-05-29", "10.13.2", "10.13.6", "11.4", "4.3.1", "11.4", ""},
    {"9.4.1", "2018-06-13", "10.13.2", "10.13.6", "11.4.1", "4.3.1", "11.4.1", ""},
    // Xcode 10.x
    {"10.0", "2018-09-17", "10.13.6", "10.14", "12.0", "5.0", "12.0", ""},
    {"10.1", "2018-10-30", "10.13.6", "10.14.1", "12.1", "5.1", "12.1", ""},
    {"10.2", "2019-03-04", "10.14.3", "10.14.4", "12.2", "5.2", "12.2", ""},
    {"10.2.1", "2019-04-17", "10.14.3", "10.14.4", "12.2", "5.2", "12.2", ""},
    {"10.3", "2019-07-22", "10.14.3", "10.14.6", "12.4", "5.3", "12.4", ""},
    // Xcode 11.x (SwiftUI introduced)
    {"11.0", "2019-09-20", "10.14.4", "10.15", "13.0", "6.0", "13.0", ""},
    {"11.1", "2019-10-07", "10.14.4", "10.15", "13.1", "6.0", "13.0", ""},
    {"11.2", "2019-11-04", "10.14.4", "10.15.1", "13.2", "6.1", "13.2", ""},
    {"11.2.1", "2019-11-12", "10.14.4", "10.15.1", "13.2.2", "6.1", "13.2", ""},
    {"11.3", "2019-12-10", "10.14.4", "10.15.2", "13.3", "6.1.1", "13.3", ""},
    {"11.3.1", "2020-01-13", "10.14.4", "10.15.2", "13.3", "6.1.1", "13.3", ""},
    {"11.4", "2020-03-24", "10.15.2", "10.15.4", "13.4", "6.2", "13.4", ""},
    {"11.4.1", "2020-04-15", "10.15.2", "10.15.4", "13.4.1", "6.2", "13.4", ""},
    {"11.5", "2020-05-20", "10.15.2", "10.15.4", "13.5", "6.2.5", "13.4.5", ""},
    {"11.6", "2020-07-15", "10.15.2", "10.15.6", "13.6", "6.2.8", "13.4.8", ""},
    {"11.7", "2020-09-01", "10.15.2", "10.15.6", "13.7", "6.2.9", "13.4.8", ""},
    // Xcode 12.x
    {"12.0", "2020-09-16", "10.15.4", "11.0", "14.0", "7.0", "14.0", ""},
    {"12.0.1", "2020-09-24", "10.15.4", "11.0", "14.0", "7.0", "14.0", ""},
    {"12.1", "2020-10-20", "10.15.4", "11.0", "14.1", "7.0.1", "14.0.1", ""},
    {"12.2", "2020-11-12", "10.15.4", "11.0.1", "14.2", "7.1", "14.2", ""},
    {"12.3", "2020-12-14", "10.15.4", "11.1", "14.3", "7.2", "14.3", ""},
    {"12.4", "2021-01-26", "10.15.4", "11.1", "14.4", "7.3", "14.4", ""},
    {"12.5", "2021-04-26", "11.0", "11.3", "14.5", "7.4", "14.5", ""},
    {"12.5.1", "2021-06-21", "11.0", "11.3", "14.5", "7.4", "14.5", ""},
    // Xcode 13.x
    {"13.0", "2021-09-20", "11.3", "12.0", "15.0", "8.0", "15.0", ""},
    {"13.1", "2021-10-25", "11.3", "12.0.1", "15.0", "8.0", "15.0", ""},
    {"13.2", "2021-12-13", "11.3", "12.1", "15.2", "8.3", "15.2", ""},
    {"13.2.1", "2021-12-17", "11.3", "12.1", "15.2", "8.3", "15.2", ""},
    {"13.3", "2022-03-14", "11.3", "12.3", "15.4", "8.5", "15.4", ""},
    {"13.3.1", "2022-04-11", "11.3", "12.3", "15.4", "8.5", "15.4", ""},
    {"13.4", "2022-05-16", "12.0", "12.3", "15.5", "8.5", "15.5", ""},
    {"13.4.1", "2022-06-02", "12.0", "12.3", "15.5", "8.5", "15.5", ""},
    // Xcode 14.x
    {"14.0", "2022-09-12", "12.5", "13.0", "16.0", "9.0", "16.0", ""},
    {"14.0.1", "2022-09-26", "12.5", "13.0", "16.0", "9.0", "16.0", ""},
    {"14.1", "2022-11-02", "12.5", "13.1", "16.1", "9.1", "16.1", ""},
    {"14.2", "2022-12-13", "12.5", "13.1", "16.2", "9.1", "16.1", ""},
    {"14.3", "2023-03-30", "13.0", "13.3", "16.4", "9.4", "16.4", ""},
    {"14.3.1", "2023-06-01", "13.0", "13.3", "16.4", "9.4", "16.4", ""},
    // Xcode 15.x
    {"15.0", "2023-09-18", "13.5", "14.0", "17.0", "10.0", "17.0", "1.0"},
    {"15.0.1", "2023-10-18", "13.5", "14.0", "17.0", "10.0", "17.0", "1.0"},
    {"15.1", "2023-12-11", "13.5", "14.2", "17.2", "10.2", "17.2", "1.1"},
    {"15.2", "2024-01-08", "14.0", "14.2", "17.2", "10.2", "17.2", "1.1"},
    {"15.3", "2024-02-27", "14.0", "14.4", "17.4", "10.4", "17.4", "1.1"},
    {"15.4", "2024-05-13", "14.0", "14.5", "17.5", "10.5", "17.5", "1.2"},
    // Xcode 16.x
    {"16.0", "2024-09-16", "14.5", "15.0", "18.0", "11.0", "18.0", "2.0"},
    {"16.1", "2024-10-28", "14.5", "15.1", "18.1", "11.1", "18.1", "2.1"},
    {"16.2", "2024-12-11", "14.5", "15.2", "18.2", "11.2", "18.2", "2.2"},
    {"16.3", "2025-03-31", "14.5", "15.4", "18.4", "11.4", "18.4", "2.4"},
    {"16.4", "2025-05-29", "14.5", "15.5", "18.5", "11.5", "18.5", "2.5"},
    // Xcode 26.x
    {"26.0", "2025-09-15", "15.6", "26.0", "26.0", "26.0", "26.0", "26.0"},
    {"26.0.1", "2025-09-22", "15.6", "26.0", "26.0", "26.0", "26.0", "26.0"},
    {"26.1", "2025-11-03", "15.6", "26.1", "26.1", "26.1", "26.1", "26.1"},
    {"26.1.1", "2025-11-11", "15.6", "26.1", "26.1", "26.1", "26.1", "26.1"},
    {"26.2", "2025-12-12", "15.6", "26.2", "26.2", "26.2", "26.2", "26.2"},
    // Xcode 27.x
    {"27.0", "2026-09-14", "26.5", "27.0", "27.0", "27.0", "27.0", "27.0"},
};

QString XMACH::getXcodeVersionFromSDK(const QString &sSDKVersion, XBinary::OSNAME osName)
{
    QString sResult;

    // Determine which SDK column to search based on OS name
    qint32 nSDKColumn = -1;

    if ((osName == XBinary::OSNAME_MACOS) || (osName == XBinary::OSNAME_OS_X) || (osName == XBinary::OSNAME_MAC_OS_X)) {
        nSDKColumn = 0;  // sMacOSSDK
    } else if ((osName == XBinary::OSNAME_IPHONEOS) || (osName == XBinary::OSNAME_IOS) || (osName == XBinary::OSNAME_IPADOS)) {
        nSDKColumn = 1;  // siOSSDK
    } else if (osName == XBinary::OSNAME_WATCHOS) {
        nSDKColumn = 2;  // sWatchOSSDK
    } else if (osName == XBinary::OSNAME_TVOS) {
        nSDKColumn = 3;  // sTvOSSDK
    }

    if (nSDKColumn != -1) {
        qint32 nNumberOfRecords = sizeof(_TABLE_XCODE_VERSIONS) / sizeof(XCODE_VERSION_RECORD);

        // Normalize input SDK version (remove trailing ".0" components for comparison)
        QString sNormalizedInput = sSDKVersion;
        while (sNormalizedInput.endsWith(".0") && sNormalizedInput.count('.') > 0) {
            sNormalizedInput.chop(2);
        }

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            QString sTableSDK;

            // Get the SDK version from the appropriate column
            if (nSDKColumn == 0) {
                sTableSDK = _TABLE_XCODE_VERSIONS[i].sMacOSSDK;
            } else if (nSDKColumn == 1) {
                sTableSDK = _TABLE_XCODE_VERSIONS[i].siOSSDK;
            } else if (nSDKColumn == 2) {
                sTableSDK = _TABLE_XCODE_VERSIONS[i].sWatchOSSDK;
            } else if (nSDKColumn == 3) {
                sTableSDK = _TABLE_XCODE_VERSIONS[i].sTvOSSDK;
            }

            // Normalize table SDK version (remove trailing ".0" components for comparison)
            QString sNormalizedTable = sTableSDK;
            while (sNormalizedTable.endsWith(".0") && sNormalizedTable.count('.') > 0) {
                sNormalizedTable.chop(2);
            }

            // Match the SDK version (normalized comparison: 1.0 == 1.0.0)
            if (sNormalizedTable == sNormalizedInput) {
                sResult = _TABLE_XCODE_VERSIONS[i].sVersion;
                break;
            }
        }
    }

    return sResult;
}

QString XMACH::getClangVersionFromSDK(const QString &sSDKVersion, XBinary::OSNAME osName)
{
    QString sResult;

    // First get the Xcode version from SDK
    QString sXcodeVersion = getXcodeVersionFromSDK(sSDKVersion, osName);

    if (!sXcodeVersion.isEmpty()) {
        // Search for the Xcode version in the toolchain table
        qint32 nNumberOfRecords = sizeof(_TABLE_XCODE_TOOLCHAINS_5) / sizeof(XCODE_TOOLCHAIN_RECORD_5);

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            if (_TABLE_XCODE_TOOLCHAINS_5[i].sVersion == sXcodeVersion) {
                sResult = _TABLE_XCODE_TOOLCHAINS_5[i].sClangVersion;
                break;
            }
        }
    }

    return sResult;
}

QString XMACH::getSwiftVersionFromSDK(const QString &sSDKVersion, XBinary::OSNAME osName)
{
    QString sResult;

    // First get the Xcode version from SDK
    QString sXcodeVersion = getXcodeVersionFromSDK(sSDKVersion, osName);

    if (!sXcodeVersion.isEmpty()) {
        // Search for the Xcode version in the toolchain table
        qint32 nNumberOfRecords = sizeof(_TABLE_XCODE_TOOLCHAINS_5) / sizeof(XCODE_TOOLCHAIN_RECORD_5);

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            if (_TABLE_XCODE_TOOLCHAINS_5[i].sVersion == sXcodeVersion) {
                sResult = _TABLE_XCODE_TOOLCHAINS_5[i].sSwiftVersion;
                break;
            }
        }
    }

    return sResult;
}

XMACH::XMACH(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress) : XBinary(pDevice, bIsImage, nModuleAddress)
{
}

XMACH::~XMACH()
{
}

bool XMACH::isValid(PDSTRUCT *pPdStruct)
{
    bool bResult = false;

    quint32 nMagic = read_uint32(0);

    if ((nMagic == XMACH_DEF::S_MH_MAGIC) || (nMagic == XMACH_DEF::S_MH_CIGAM) || (nMagic == XMACH_DEF::S_MH_MAGIC_64) || (nMagic == XMACH_DEF::S_MH_CIGAM_64)) {
        bool bIs64 = ((nMagic == XMACH_DEF::S_MH_MAGIC_64) || (nMagic == XMACH_DEF::S_MH_CIGAM_64));
        bool bIsBigEndian = ((nMagic == XMACH_DEF::S_MH_CIGAM) || (nMagic == XMACH_DEF::S_MH_CIGAM_64));
        qint64 nHeaderSize = bIs64 ? sizeof(XMACH_DEF::mach_header_64) : sizeof(XMACH_DEF::mach_header);
        qint64 nFileSize = getSize();

        if (checkOffsetSize(0, nHeaderSize)) {
            quint32 nFileType = read_uint32(offsetof(XMACH_DEF::mach_header, filetype), bIsBigEndian);
            bool bFileTypeValid = false;
            qint32 nNumberOfFileTypes = sizeof(_TABLE_XMACH_HeaderFileTypes) / sizeof(XBinary::XIDSTRING);

            for (qint32 i = 0; i < nNumberOfFileTypes; i++) {
                if (_TABLE_XMACH_HeaderFileTypes[i].nID == nFileType) {
                    bFileTypeValid = true;
                    break;
                }
            }

            if (bFileTypeValid) {
                quint32 nNumberOfCommands = read_uint32(offsetof(XMACH_DEF::mach_header, ncmds), bIsBigEndian);
                quint32 nSizeOfCommands = read_uint32(offsetof(XMACH_DEF::mach_header, sizeofcmds), bIsBigEndian);

                if ((nNumberOfCommands <= 0xFFFF) && ((qint64)nSizeOfCommands <= (nFileSize - nHeaderSize)) && checkOffsetSize(nHeaderSize, nSizeOfCommands)) {
                    qint64 nOffset = nHeaderSize;
                    qint64 nCommandsSize = 0;
                    qint32 nParsedCommands = 0;

                    for (qint32 i = 0; (i < (qint32)nNumberOfCommands) && isPdStructNotCanceled(pPdStruct); i++) {
                        if ((nCommandsSize + (qint64)sizeof(XMACH_DEF::load_command)) > nSizeOfCommands) {
                            break;
                        }

                        quint32 nCommandSize = read_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);

                        if ((nCommandSize < sizeof(XMACH_DEF::load_command)) || ((nCommandsSize + nCommandSize) > nSizeOfCommands)) {
                            break;
                        }

                        nOffset += nCommandSize;
                        nCommandsSize += nCommandSize;
                        nParsedCommands++;
                    }

                    bResult = ((quint32)nParsedCommands == nNumberOfCommands) && (nCommandsSize == nSizeOfCommands);
                }
            }
        }
    }

    return bResult;
}

bool XMACH::isValid(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress, PDSTRUCT *pPdStruct)
{
    XMACH xmach(pDevice, bIsImage, nModuleAddress);

    return xmach.isValid(pPdStruct);
}

bool XMACH::isExecutable()
{
    return true;
}

XBinary::MODE XMACH::getMode(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress)
{
    XMACH xmach(pDevice, bIsImage, nModuleAddress);

    return xmach.getMode();
}

XBinary::ENDIAN XMACH::getEndian()
{
    ENDIAN result = ENDIAN_UNKNOWN;

    quint32 nData = read_uint32(0);

    if ((nData == XMACH_DEF::S_MH_MAGIC) || (nData == XMACH_DEF::S_MH_MAGIC_64)) {
        result = ENDIAN_LITTLE;
    } else if ((nData == XMACH_DEF::S_MH_CIGAM) || (nData == XMACH_DEF::S_MH_CIGAM_64)) {
        result = ENDIAN_BIG;
    }

    return result;
}

qint64 XMACH::getHeaderOffset()
{
    return 0;
}

qint64 XMACH::getHeader32Size()
{
    return sizeof(XMACH_DEF::mach_header);
}

qint64 XMACH::getHeader64Size()
{
    return sizeof(XMACH_DEF::mach_header_64);
}

quint32 XMACH::getHeader_magic()
{
    return read_uint32(offsetof(XMACH_DEF::mach_header, magic));
}

qint32 XMACH::getHeader_cputype()
{
    return read_int32(offsetof(XMACH_DEF::mach_header, cputype), isBigEndian());
}

qint32 XMACH::getHeader_cpusubtype()
{
    return read_int32(offsetof(XMACH_DEF::mach_header, cpusubtype), isBigEndian());
}

quint32 XMACH::getHeader_filetype()
{
    return read_uint32(offsetof(XMACH_DEF::mach_header, filetype), isBigEndian());
}

quint32 XMACH::getHeader_ncmds()
{
    return read_uint32(offsetof(XMACH_DEF::mach_header, ncmds), isBigEndian());
}

quint32 XMACH::getHeader_sizeofcmds()
{
    return read_uint32(offsetof(XMACH_DEF::mach_header, sizeofcmds), isBigEndian());
}

quint32 XMACH::getHeader_flags()
{
    return read_uint32(offsetof(XMACH_DEF::mach_header, flags), isBigEndian());
}

quint32 XMACH::getHeader_reserved()
{
    return read_uint32(offsetof(XMACH_DEF::mach_header_64, reserved), isBigEndian());
}

void XMACH::setHeader_magic(quint32 nValue)
{
    write_uint32(offsetof(XMACH_DEF::mach_header, magic), nValue);
}

void XMACH::setHeader_cputype(qint32 nValue)
{
    write_int32(offsetof(XMACH_DEF::mach_header, cputype), nValue, isBigEndian());
}

void XMACH::setHeader_cpusubtype(qint32 nValue)
{
    write_int32(offsetof(XMACH_DEF::mach_header, cpusubtype), nValue, isBigEndian());
}

void XMACH::setHeader_filetype(quint32 nValue)
{
    write_uint32(offsetof(XMACH_DEF::mach_header, filetype), nValue, isBigEndian());
}

void XMACH::setHeader_ncmds(quint32 nValue)
{
    write_uint32(offsetof(XMACH_DEF::mach_header, ncmds), nValue, isBigEndian());
}

void XMACH::setHeader_sizeofcmds(quint32 nValue)
{
    write_uint32(offsetof(XMACH_DEF::mach_header, sizeofcmds), nValue, isBigEndian());
}

void XMACH::setHeader_flags(quint32 nValue)
{
    write_uint32(offsetof(XMACH_DEF::mach_header, flags), nValue, isBigEndian());
}

void XMACH::setHeader_reserved(quint32 nValue)
{
    write_uint32(offsetof(XMACH_DEF::mach_header_64, reserved), nValue, isBigEndian());
}

qint64 XMACH::getHeaderSize()
{
    qint64 nResult = 0;

    if (is64()) {
        nResult = sizeof(XMACH_DEF::mach_header_64);
    } else {
        nResult = sizeof(XMACH_DEF::mach_header);
    }

    return nResult;
}

XMACH_DEF::mach_header XMACH::_read_mach_header(qint64 nOffset)
{
    XMACH_DEF::mach_header result = {};

    result.magic = read_uint32(nOffset);

    bool bIsBigEndian = false;

    if (result.magic == XMACH_DEF::S_MH_CIGAM) {
        bIsBigEndian = true;
    }

    result.cputype = read_int32(nOffset + offsetof(XMACH_DEF::mach_header, cputype), bIsBigEndian);
    result.cpusubtype = read_int32(nOffset + offsetof(XMACH_DEF::mach_header, cpusubtype), bIsBigEndian);
    result.filetype = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header, filetype), bIsBigEndian);
    result.ncmds = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header, ncmds), bIsBigEndian);
    result.sizeofcmds = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header, sizeofcmds), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header, flags), bIsBigEndian);

    return result;
}

XMACH_DEF::mach_header_64 XMACH::_read_mach_header_64(qint64 nOffset)
{
    XMACH_DEF::mach_header_64 result = {};

    result.magic = read_uint32(nOffset);

    bool bIsBigEndian = false;

    if (result.magic == XMACH_DEF::S_MH_CIGAM_64) {
        bIsBigEndian = true;
    }

    result.cputype = read_int32(nOffset + offsetof(XMACH_DEF::mach_header_64, cputype), bIsBigEndian);
    result.cpusubtype = read_int32(nOffset + offsetof(XMACH_DEF::mach_header_64, cpusubtype), bIsBigEndian);
    result.filetype = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header_64, filetype), bIsBigEndian);
    result.ncmds = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header_64, ncmds), bIsBigEndian);
    result.sizeofcmds = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header_64, sizeofcmds), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header_64, flags), bIsBigEndian);
    result.reserved = read_uint32(nOffset + offsetof(XMACH_DEF::mach_header_64, reserved), bIsBigEndian);

    return result;
}

QMap<quint64, QString> XMACH::getHeaderMagics()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_HeaderMagics, sizeof(_TABLE_XMACH_HeaderMagics) / sizeof(XBinary::XIDSTRING), "MH_");
}

QMap<quint64, QString> XMACH::getHeaderMagicsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_HeaderMagics, sizeof(_TABLE_XMACH_HeaderMagics) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getHeaderCpuTypes()
{
    // https://opensource.apple.com/source/cctools/cctools-836/include/mach/machine.h
    // https://github.com/apple-oss-distributions
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_HeaderCpuTypes, sizeof(_TABLE_XMACH_HeaderCpuTypes) / sizeof(XBinary::XIDSTRING), "CPU_TYPE_");
}

QMap<quint64, QString> XMACH::getHeaderCpuTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_HeaderCpuTypes, sizeof(_TABLE_XMACH_HeaderCpuTypes) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getHeaderCpuSubTypes(quint32 nCpuType)
{
    if (nCpuType == XMACH_DEF::S_CPU_TYPE_VAX)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesVAX, sizeof(_TABLE_XMACH_CpuSubTypesVAX) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_ROMP)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesROMP, sizeof(_TABLE_XMACH_CpuSubTypesROMP) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_NS32032) || (nCpuType == XMACH_DEF::S_CPU_TYPE_NS32332) || (nCpuType == XMACH_DEF::S_CPU_TYPE_NS32532))
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesNS32, sizeof(_TABLE_XMACH_CpuSubTypesNS32) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_I386) || (nCpuType == XMACH_DEF::S_CPU_TYPE_X86_64))
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesI386, sizeof(_TABLE_XMACH_CpuSubTypesI386) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MIPS)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesMIPS, sizeof(_TABLE_XMACH_CpuSubTypesMIPS) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC680x0)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesMC680x0, sizeof(_TABLE_XMACH_CpuSubTypesMC680x0) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_HPPA)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesHPPA, sizeof(_TABLE_XMACH_CpuSubTypesHPPA) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_ARM) || (nCpuType == XMACH_DEF::S_CPU_TYPE_ARM64))
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesARM, sizeof(_TABLE_XMACH_CpuSubTypesARM) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC88000)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesMC88000, sizeof(_TABLE_XMACH_CpuSubTypesMC88000) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC98000)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesMC98000, sizeof(_TABLE_XMACH_CpuSubTypesMC98000) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_I860)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesI860, sizeof(_TABLE_XMACH_CpuSubTypesI860) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_RS6000)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesRS6000, sizeof(_TABLE_XMACH_CpuSubTypesRS6000) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_SPARC)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesSPARC, sizeof(_TABLE_XMACH_CpuSubTypesSPARC) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_POWERPC) || (nCpuType == XMACH_DEF::S_CPU_TYPE_POWERPC64))
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesPOWERPC, sizeof(_TABLE_XMACH_CpuSubTypesPOWERPC) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_VEO)
        return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_CpuSubTypesVEO, sizeof(_TABLE_XMACH_CpuSubTypesVEO) / sizeof(XBinary::XIDSTRING), "CPU_SUBTYPE_");

    return {};
}

QMap<quint64, QString> XMACH::getHeaderCpuSubTypesS(quint32 nCpuType)
{
    if (nCpuType == XMACH_DEF::S_CPU_TYPE_VAX)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesVAX, sizeof(_TABLE_XMACH_CpuSubTypesVAX) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_ROMP)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesROMP, sizeof(_TABLE_XMACH_CpuSubTypesROMP) / sizeof(XBinary::XIDSTRING));
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_NS32032) || (nCpuType == XMACH_DEF::S_CPU_TYPE_NS32332) || (nCpuType == XMACH_DEF::S_CPU_TYPE_NS32532))
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesNS32, sizeof(_TABLE_XMACH_CpuSubTypesNS32) / sizeof(XBinary::XIDSTRING));
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_I386) || (nCpuType == XMACH_DEF::S_CPU_TYPE_X86_64))
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesI386, sizeof(_TABLE_XMACH_CpuSubTypesI386) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MIPS)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesMIPS, sizeof(_TABLE_XMACH_CpuSubTypesMIPS) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC680x0)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesMC680x0, sizeof(_TABLE_XMACH_CpuSubTypesMC680x0) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_HPPA)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesHPPA, sizeof(_TABLE_XMACH_CpuSubTypesHPPA) / sizeof(XBinary::XIDSTRING));
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_ARM) || (nCpuType == XMACH_DEF::S_CPU_TYPE_ARM64))
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesARM, sizeof(_TABLE_XMACH_CpuSubTypesARM) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC88000)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesMC88000, sizeof(_TABLE_XMACH_CpuSubTypesMC88000) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC98000)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesMC98000, sizeof(_TABLE_XMACH_CpuSubTypesMC98000) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_I860)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesI860, sizeof(_TABLE_XMACH_CpuSubTypesI860) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_RS6000)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesRS6000, sizeof(_TABLE_XMACH_CpuSubTypesRS6000) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_SPARC)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesSPARC, sizeof(_TABLE_XMACH_CpuSubTypesSPARC) / sizeof(XBinary::XIDSTRING));
    else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_POWERPC) || (nCpuType == XMACH_DEF::S_CPU_TYPE_POWERPC64))
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesPOWERPC, sizeof(_TABLE_XMACH_CpuSubTypesPOWERPC) / sizeof(XBinary::XIDSTRING));
    else if (nCpuType == XMACH_DEF::S_CPU_TYPE_VEO)
        return XBinary::XIDSTRING_createMap(_TABLE_XMACH_CpuSubTypesVEO, sizeof(_TABLE_XMACH_CpuSubTypesVEO) / sizeof(XBinary::XIDSTRING));

    return {};
}

QMap<quint64, QString> XMACH::getHeaderFileTypes()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_HeaderFileTypes, sizeof(_TABLE_XMACH_HeaderFileTypes) / sizeof(XBinary::XIDSTRING), "MH_");
}

QMap<quint64, QString> XMACH::getHeaderFileTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_HeaderFileTypes, sizeof(_TABLE_XMACH_HeaderFileTypes) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getHeaderFlags()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_HeaderFlags, sizeof(_TABLE_XMACH_HeaderFlags) / sizeof(XBinary::XIDSTRING), "MH_");
}

QMap<quint64, QString> XMACH::getHeaderFlagsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_HeaderFlags, sizeof(_TABLE_XMACH_HeaderFlags) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getLoadCommandTypes()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_LoadCommandTypes, sizeof(_TABLE_XMACH_LoadCommandTypes) / sizeof(XBinary::XIDSTRING), "LC_");
}

QMap<quint64, QString> XMACH::getLoadCommandTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_LoadCommandTypes, sizeof(_TABLE_XMACH_LoadCommandTypes) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getVMProtections()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_VMProtections, sizeof(_TABLE_XMACH_VMProtections) / sizeof(XBinary::XIDSTRING), "VM_PROT_");
}

QMap<quint64, QString> XMACH::getVMProtectionsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_VMProtections, sizeof(_TABLE_XMACH_VMProtections) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getSectionFlagsTypes()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_SectionFlagsTypes, sizeof(_TABLE_XMACH_SectionFlagsTypes) / sizeof(XBinary::XIDSTRING), "S_");
}

QMap<quint64, QString> XMACH::getSectionFlagsTypesS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_SectionFlagsTypes, sizeof(_TABLE_XMACH_SectionFlagsTypes) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getSectionAttributesUsr()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_SectionAttributesUsr, sizeof(_TABLE_XMACH_SectionAttributesUsr) / sizeof(XBinary::XIDSTRING), "S_ATTR_");
}

QMap<quint64, QString> XMACH::getSectionAttributesUsrS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_SectionAttributesUsr, sizeof(_TABLE_XMACH_SectionAttributesUsr) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getSectionAttributesSys()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_SectionAttributesSys, sizeof(_TABLE_XMACH_SectionAttributesSys) / sizeof(XBinary::XIDSTRING), "S_ATTR_");
}

QMap<quint64, QString> XMACH::getSectionAttributesSysS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_SectionAttributesSys, sizeof(_TABLE_XMACH_SectionAttributesSys) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getDICEKinds()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_DICEKinds, sizeof(_TABLE_XMACH_DICEKinds) / sizeof(XBinary::XIDSTRING), "DICE_KIND_");
}

QMap<quint64, QString> XMACH::getDICEKindsS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_DICEKinds, sizeof(_TABLE_XMACH_DICEKinds) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getPlatform()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_Platforms, sizeof(_TABLE_XMACH_Platforms) / sizeof(XBinary::XIDSTRING), "PLATFORM_");
}

QMap<quint64, QString> XMACH::getPlatformS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_Platforms, sizeof(_TABLE_XMACH_Platforms) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getBuildTool()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_BuildTools, sizeof(_TABLE_XMACH_BuildTools) / sizeof(XBinary::XIDSTRING), "TOOL_");
}

QMap<quint64, QString> XMACH::getBuildToolS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_BuildTools, sizeof(_TABLE_XMACH_BuildTools) / sizeof(XBinary::XIDSTRING));
}

QMap<quint64, QString> XMACH::getDyldChainedImport()
{
    return XBinary::XIDSTRING_createMapPrefix(_TABLE_XMACH_DyldChainedImports, sizeof(_TABLE_XMACH_DyldChainedImports) / sizeof(XBinary::XIDSTRING), "DYLD_CHAINED_");
}

QMap<quint64, QString> XMACH::getDyldChainedImportS()
{
    return XBinary::XIDSTRING_createMap(_TABLE_XMACH_DyldChainedImports, sizeof(_TABLE_XMACH_DyldChainedImports) / sizeof(XBinary::XIDSTRING));
}

XBinary::XIDSTRING *XMACH::getHeaderCpuTypesTablePtr(qint32 *pSize)
{
    if (pSize) {
        *pSize = sizeof(_TABLE_XMACH_HeaderCpuTypes) / sizeof(XBinary::XIDSTRING);
    }
    return _TABLE_XMACH_HeaderCpuTypes;
}

XMACH::COMMAND_RECORD XMACH::_readLoadCommand(qint64 nOffset, bool bIsBigEndian)
{
    COMMAND_RECORD result = {};

    result.nStructOffset = nOffset;
    result.nId = read_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmd), bIsBigEndian);
    result.nSize = read_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);

    return result;
}

void XMACH::_setCommand_cmd(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmd), nValue, isBigEndian());
}

void XMACH::_setCommand_cmdsize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmdsize), nValue, isBigEndian());
}

QList<XMACH::COMMAND_RECORD> XMACH::getCommandRecords(quint32 nCommandID, PDSTRUCT *pPdStruct)
{
    XBinary::PDSTRUCT pdStructEmpty = {};

    if (!pPdStruct) {
        pdStructEmpty = XBinary::createPdStruct();
        pPdStruct = &pdStructEmpty;
    }

    QList<COMMAND_RECORD> listResult;

    quint32 nNumberOfCommands = getHeader_ncmds();
    quint32 nSizeOfCommands = getHeader_sizeofcmds();

    qint64 nOffset = getHeaderSize();
    qint64 nFileSize = getSize();

    if ((nOffset >= 0) && (nOffset <= nFileSize) && ((qint64)nSizeOfCommands <= (nFileSize - nOffset))) {
        bool bIsBigEndian = isBigEndian();
        bool bIs64 = is64();

        listResult = _getCommandRecords(nOffset, nSizeOfCommands, nNumberOfCommands, bIs64, bIsBigEndian, nCommandID, pPdStruct);
    }

    return listResult;
}

QList<XMACH::COMMAND_RECORD> XMACH::getCommandRecords(quint32 nCommandID, QList<XMACH::COMMAND_RECORD> *pListCommandRecords, PDSTRUCT *pPdStruct)
{
    QList<COMMAND_RECORD> listResult;

    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; (i < nNumberOfCommands) && isPdStructNotCanceled(pPdStruct); i++) {
        if (pListCommandRecords->at(i).nId == nCommandID) {
            listResult.append(pListCommandRecords->at(i));
        }
    }

    return listResult;
}

QList<XMACH::COMMAND_RECORD> XMACH::_getCommandRecords(qint64 nDataOffset, qint64 nDataSize, qint32 nLimit, bool bIs64, bool bIsBigEndian, quint32 nCommandID,
                                                       PDSTRUCT *pPdStruct)
{
    QList<COMMAND_RECORD> listResult;

    qint64 nSize = 0;

    if (nLimit & 0xFFFF0000) {
        nLimit = 0;
    }

    for (qint32 i = 0; (i < nLimit) && isPdStructNotCanceled(pPdStruct); i++) {
        if ((nDataOffset < 0) || ((nSize + (qint64)sizeof(XMACH_DEF::load_command)) > nDataSize)) {
            break;
        }

        COMMAND_RECORD record = _readLoadCommand(nDataOffset, bIsBigEndian);

        qint64 _nSize = record.nSize;

        if ((_nSize < (qint64)sizeof(XMACH_DEF::load_command)) || ((nSize + _nSize) > nDataSize)) {
            break;
        }

        if ((nCommandID == 0) || (record.nId == nCommandID)) {
            listResult.append(record);
        }

        if (bIs64) {
            _nSize = S_ALIGN_UP(_nSize, 8);
        } else {
            _nSize = S_ALIGN_UP(_nSize, 4);
        }

        if ((nSize + _nSize) > nDataSize) {
            break;
        }

        nSize += _nSize;
        nDataOffset += _nSize;
    }

    return listResult;
}

bool XMACH::isCommandPresent(quint32 nCommandID, qint32 nIndex)
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(nCommandID);

    return isCommandPresent(nCommandID, nIndex, &listCommandRecords);
}

bool XMACH::isCommandPresent(quint32 nCommandID, qint32 nIndex, QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    return (xmachFindCommandRecord(nCommandID, nIndex, pListCommandRecords) != nullptr);
}

bool XMACH::isCommandPresent(quint32 nCommandID, QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    return isCommandPresent(nCommandID, 0, pListCommandRecords);
}

bool XMACH::isImportPresent()
{
    return isCommandPresent(XMACH_DEF::S_LC_LOAD_DYLIB);
}

bool XMACH::isExportPresent()
{
    return (get_dyld_info_command().export_size != 0) || (get_linkedit_data(XMACH_DEF::S_LC_DYLD_EXPORTS_TRIE).datasize != 0);
}

bool XMACH::isSymbolsPresent()
{
    return (get_symtab().nsyms != 0);
}

QVector<XBinary::XSYMBOL_STRUCT> XMACH::_getSymbolStructs()
{
    QVector<XSYMBOL_STRUCT> listResult;

    QList<NLIST_RECORD> listNlist = getNlistRecords();
    XBinary::OFFSETSIZE osStringTable = getStringTableOffsetSize();

    const quint8 N_TYPE = 0x0e;
    const quint8 N_EXT = 0x01;
    const quint8 N_UNDF = 0x00;

    qint32 nNumberOfSymbols = listNlist.count();

    for (qint32 i = 0; i < nNumberOfSymbols; i++) {
        const NLIST_RECORD &nlistRecord = listNlist.at(i);

        quint32 nStrx = nlistRecord.bIs64 ? nlistRecord.s.nlist64.n_strx : nlistRecord.s.nlist32.n_strx;
        quint8 nType = nlistRecord.bIs64 ? nlistRecord.s.nlist64.n_type : nlistRecord.s.nlist32.n_type;
        quint64 nValue = nlistRecord.bIs64 ? nlistRecord.s.nlist64.n_value : nlistRecord.s.nlist32.n_value;

        QString sName = getStringFromIndex(osStringTable.nOffset, osStringTable.nSize, nStrx);

        XSYMBOL_STRUCT record = {};
        record.nOffset = nlistRecord.nStructOffset;
        record.nSize = nlistRecord.bIs64 ? (qint64)sizeof(XMACH_DEF::nlist_64) : (qint64)sizeof(XMACH_DEF::nlist);
        record.nAddress = (XADDR)nValue;
        record.sName = sName;

        if ((nType & N_TYPE) == N_UNDF) {
            record.symbolType = SYMBOL_TYPE_IMPORT;
        } else if (nType & N_EXT) {
            record.symbolType = SYMBOL_TYPE_EXPORT;
        } else {
            record.symbolType = SYMBOL_TYPE_LABEL;
        }

        listResult.append(record);
    }

    return listResult;
}

QVector<XBinary::XSYMBOL_STRUCT> XMACH::getSymbolStructs()
{
    return _getSymbolStructs();
}

QVector<XBinary::XMETADATA_STRUCT> XMACH::getMetadataStructs()
{
    QVector<XMETADATA_STRUCT> listResult;

    const qint64 nUuidCommandOffset = getCommandRecordOffset(XMACH_DEF::S_LC_UUID, 0);
    if (nUuidCommandOffset != -1) {
        const qint64 nUuidOffset = nUuidCommandOffset + offsetof(XMACH_DEF::uuid_command, uuid);
        if (checkOffsetSize(nUuidOffset, 16)) {
            const QString sUuid = read_UUID_bytes(nUuidOffset);
            QString sCompactUuid = sUuid;
            sCompactUuid.remove(QChar('-'));
            if (sCompactUuid != QString(32, QChar('0'))) {
                XMETADATA_STRUCT record = {};
                record.nOffset = nUuidOffset;
                record.nSize = 16;
                record.nAddress = offsetToAddress(nUuidOffset);
                record.id = XMETADATA_ID_UUID;
                record.sName = QString("Module UUID");
                record.varValue = sUuid;
                listResult.append(record);
            }
        }
    }

    const qint64 nDylibCommandOffset = getCommandRecordOffset(XMACH_DEF::S_LC_ID_DYLIB, 0);
    if (nDylibCommandOffset != -1) {
        const qint64 nTimestampOffset = nDylibCommandOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, timestamp);
        if (checkOffsetSize(nTimestampOffset, sizeof(quint32))) {
            const quint32 nTimestamp = read_uint32(nTimestampOffset, isBigEndian());
            if (nTimestamp != 0) {
                const QDateTime dateTime = valueToTime(nTimestamp, DT_TYPE_UNIXTIME);
                if (dateTime.isValid()) {
                    XMETADATA_STRUCT record = {};
                    record.nOffset = nTimestampOffset;
                    record.nSize = sizeof(quint32);
                    record.nAddress = offsetToAddress(nTimestampOffset);
                    record.id = XMETADATA_ID_DATETIME_CREATED;
                    record.sName = QString("Dynamic library timestamp");
                    record.varValue = dateTime;
                    listResult.append(record);
                }
            }
        }
    }

    return listResult;
}

QStringList XMACH::_getDylibNamesOrdered()
{
    // dyld assigns a 1-based ordinal to every dylib-loading command in the order
    // it appears among all load commands, so collect them in that order.
    QStringList listResult;

    bool bIsBigEndian = isBigEndian();
    QList<COMMAND_RECORD> listCommands = getCommandRecords();
    qint32 nNumberOfCommands = listCommands.count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        quint32 nId = listCommands.at(i).nId;

        if ((nId == XMACH_DEF::S_LC_LOAD_DYLIB) || (nId == XMACH_DEF::S_LC_LOAD_WEAK_DYLIB) || (nId == XMACH_DEF::S_LC_REEXPORT_DYLIB) ||
            (nId == XMACH_DEF::S_LC_LOAD_UPWARD_DYLIB) || (nId == XMACH_DEF::S_LC_LAZY_LOAD_DYLIB)) {
            LIBRARY_RECORD record = _readLibraryRecord(listCommands.at(i).nStructOffset, bIsBigEndian);
            listResult.append(record.sName);
        }
    }

    return listResult;
}

QString XMACH::_libraryOrdinalToName(qint32 nOrdinal, const QStringList &listNames)
{
    QString sResult;

    if ((nOrdinal >= 1) && (nOrdinal <= listNames.count())) {
        sResult = listNames.at(nOrdinal - 1);
        // The Library column is narrow, so show the leaf name, not the full path.
        qint32 nSlash = sResult.lastIndexOf(QChar('/'));
        if (nSlash >= 0) {
            sResult = sResult.mid(nSlash + 1);
        }
    } else if (nOrdinal == 0) {
        sResult = QString("(self)");
    } else if ((nOrdinal == 0xFF) || (nOrdinal == 0xFFFF) || (nOrdinal == -1)) {
        sResult = QString("(main executable)");
    } else if ((nOrdinal == 0xFE) || (nOrdinal == 0xFFFE) || (nOrdinal == -2)) {
        sResult = QString("(flat lookup)");
    } else if ((nOrdinal == 0xFD) || (nOrdinal == 0xFFFD) || (nOrdinal == -3)) {
        sResult = QString("(weak lookup)");
    }

    return sResult;
}

QVector<XBinary::XIMPORT_STRUCT> XMACH::getImportStructs()
{
    QVector<XIMPORT_STRUCT> listResult;

    QStringList listDylibNames = _getDylibNamesOrdered();

    // Preferred source: LC_DYLD_CHAINED_FIXUPS imports (modern binaries). Each
    // import carries its library ordinal + symbol name, so we get real library
    // attribution that the plain nlist undefined-symbol list lacks.
    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS);

    if ((led.dataoff != 0) && (led.datasize != 0) && checkOffsetSize(led.dataoff, (qint64)sizeof(XMACH_DEF::dyld_chained_fixups_header))) {
        XMACH_DEF::dyld_chained_fixups_header header = _read_dyld_chained_fixups_header(led.dataoff);

        if (header.imports_count > 0) {
            qint32 nImportSize = 4;
            bool bIsAddend64 = (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT_ADDEND64);
            if (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT_ADDEND) {
                nImportSize = 8;
            } else if (bIsAddend64) {
                nImportSize = 16;
            }

            qint64 nImportsOffset = led.dataoff + header.imports_offset;
            qint64 nSymbolsOffset = led.dataoff + header.symbols_offset;
            qint32 nCount = (qint32)qMin(header.imports_count, (quint32)0x10000);

            if (checkOffsetSize(nImportsOffset, (qint64)nCount * nImportSize)) {
                bool bIsBigEndian = (getEndian() == ENDIAN_BIG);

                for (qint32 i = 0; i < nCount; i++) {
                    qint64 nRowOffset = nImportsOffset + (qint64)i * nImportSize;
                    quint32 nEntry = read_uint32(nRowOffset, bIsBigEndian);
                    qint32 nLibOrdinal = 0;
                    quint32 nNameOffset = 0;

                    if (bIsAddend64) {
                        // {lib_ordinal:16, weak:1, reserved:15, name_offset:32}
                        nLibOrdinal = (qint32)(nEntry & 0xFFFF);
                        nNameOffset = read_uint32(nRowOffset + 4, bIsBigEndian);
                    } else {
                        // {lib_ordinal:8, weak:1, name_offset:23}
                        nLibOrdinal = (qint32)(nEntry & 0xFF);
                        nNameOffset = nEntry >> 9;
                    }

                    QString sName;
                    if (checkOffsetSize(nSymbolsOffset + nNameOffset, 1)) {
                        sName = read_ansiString(nSymbolsOffset + nNameOffset, 256);
                    }

                    if (!sName.isEmpty()) {
                        XIMPORT_STRUCT record = {};
                        record.nOffset = nRowOffset;
                        record.nSize = nImportSize;
                        record.nAddress = (XADDR)-1;
                        record.sLibrary = _libraryOrdinalToName(nLibOrdinal, listDylibNames);
                        record.sFunction = sName;
                        record.nOrdinal = nLibOrdinal;

                        listResult.append(record);
                    }
                }

                return listResult;
            }
        }
    }

    // Fallback: undefined external nlist symbols. Two-level-namespace binaries
    // store the source library ordinal in the high byte of n_desc.
    QList<NLIST_RECORD> listNlist = getNlistRecords();
    XBinary::OFFSETSIZE osStringTable = getStringTableOffsetSize();

    const quint8 N_STAB = 0xe0;
    const quint8 N_TYPE = 0x0e;
    const quint8 N_EXT = 0x01;
    const quint8 N_UNDF = 0x00;

    qint32 nNumberOfSymbols = listNlist.count();

    for (qint32 i = 0; i < nNumberOfSymbols; i++) {
        const NLIST_RECORD &nlistRecord = listNlist.at(i);

        quint32 nStrx = nlistRecord.bIs64 ? nlistRecord.s.nlist64.n_strx : nlistRecord.s.nlist32.n_strx;
        quint8 nType = nlistRecord.bIs64 ? nlistRecord.s.nlist64.n_type : nlistRecord.s.nlist32.n_type;
        quint16 nDesc = nlistRecord.bIs64 ? nlistRecord.s.nlist64.n_desc : nlistRecord.s.nlist32.n_desc;

        // A real import is an UNDEFINED EXTERNAL symbol; skip debug (STAB) entries
        // whose n_type also happens to have the UNDF type bits clear.
        if (((nType & N_STAB) == 0) && ((nType & N_TYPE) == N_UNDF) && (nType & N_EXT)) {
            QString sName = getStringFromIndex(osStringTable.nOffset, osStringTable.nSize, nStrx);

            if (!sName.isEmpty()) {
                qint32 nLibOrdinal = (qint32)((nDesc >> 8) & 0xFF);

                XIMPORT_STRUCT record = {};
                record.nOffset = nlistRecord.nStructOffset;
                record.nSize = nlistRecord.bIs64 ? (qint64)sizeof(XMACH_DEF::nlist_64) : (qint64)sizeof(XMACH_DEF::nlist);
                record.nAddress = (XADDR)-1;
                record.sLibrary = _libraryOrdinalToName(nLibOrdinal, listDylibNames);
                record.sFunction = sName;
                record.nOrdinal = nLibOrdinal;

                listResult.append(record);
            }
        }
    }

    return listResult;
}

QVector<XBinary::XEXPORT_STRUCT> XMACH::getExportStructs()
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

quint32 XMACH::getCommandId(qint32 nIndex, QList<COMMAND_RECORD> *pListCommandRecords)
{
    quint32 nResult = 0;

    qint32 nNumberOfCommands = pListCommandRecords->count();

    if ((nIndex >= 0) && (nIndex < nNumberOfCommands)) {
        nResult = pListCommandRecords->at(nIndex).nId;
    }

    return nResult;
}

QByteArray XMACH::getCommandData(quint32 nCommandID, qint32 nIndex)
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(nCommandID);

    return getCommandData(nCommandID, nIndex, &listCommandRecords);
}

bool XMACH::setCommandData(quint32 nCommandID, const QByteArray &baData, qint32 nIndex)
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(nCommandID);

    return setCommandData(nCommandID, baData, nIndex, &listCommandRecords);
}

QByteArray XMACH::getCommandData(quint32 nCommandID, qint32 nIndex, QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    QByteArray baResult;

    const COMMAND_RECORD *pRecord = xmachFindCommandRecord(nCommandID, nIndex, pListCommandRecords);

    if (pRecord) {
        baResult = read_array(pRecord->nStructOffset, pRecord->nSize);
    }

    return baResult;
}

bool XMACH::setCommandData(quint32 nCommandID, const QByteArray &baData, qint32 nIndex, QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    bool bResult = false;

    const COMMAND_RECORD *pRecord = xmachFindCommandRecord(nCommandID, nIndex, pListCommandRecords);

    if (pRecord) {
        qint32 nSize = baData.size();

        if (nSize == pRecord->nSize) {
            bResult = (write_array(pRecord->nStructOffset, baData.data(), pRecord->nSize) == nSize);
        }
    }

    return bResult;
}

qint64 XMACH::getCommandRecordOffset(quint32 nCommandID, qint32 nIndex)
{
    qint64 nResult = -1;

    QList<COMMAND_RECORD> listCR = getCommandRecords(nCommandID);
    const COMMAND_RECORD *pRecord = xmachFindCommandRecord(nCommandID, nIndex, &listCR);

    if (pRecord) {
        nResult = pRecord->nStructOffset;
    }

    return nResult;
}

qint64 XMACH::getCommandRecordOffset(quint32 nCommandID, qint32 nIndex, QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    qint64 nResult = -1;

    const COMMAND_RECORD *pRecord = xmachFindCommandRecord(nCommandID, nIndex, pListCommandRecords);

    if (pRecord) {
        nResult = pRecord->nStructOffset;
    }

    return nResult;
}

qint64 XMACH::getCommandHeaderSize()
{
    return sizeof(XMACH_DEF::load_command);
}

qint64 XMACH::getAddressOfEntryPoint(XBinary::_MEMORY_MAP *pMemoryMap)
{
    qint64 nResult = -1;

    bool bIsBigEndian = isBigEndian();

    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    if (isCommandPresent(XMACH_DEF::S_LC_MAIN, &listCommandRecords)) {
        qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_MAIN, 0, &listCommandRecords);

        qint64 nEntryPointOffset = read_uint64(nOffset + offsetof(XMACH_DEF::entry_point_command, entryoff), bIsBigEndian);

        nResult = offsetToAddress(pMemoryMap, nEntryPointOffset);
        //        nResult=nEntryPointOffset+getMo; // TODO Check
    } else if (isCommandPresent(XMACH_DEF::S_LC_UNIXTHREAD,
                                &listCommandRecords))  // TODO Check LC_THREAD
    {
        qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_UNIXTHREAD, 0, &listCommandRecords);

        quint32 nMachine = getHeader_cputype();

        nOffset += sizeof(XMACH_DEF::load_command);

        //        XMACH_DEF::state_hdr_t _state_hdr=_read_state_hdr_t(nOffset);

        nOffset += sizeof(XMACH_DEF::state_hdr_t);

        if (nMachine == XMACH_DEF::S_CPU_TYPE_I386) {
            nResult = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eip), bIsBigEndian);
        } else if (nMachine == XMACH_DEF::S_CPU_TYPE_X86_64) {
            nResult = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rip), bIsBigEndian);
        } else if (nMachine == XMACH_DEF::S_CPU_TYPE_ARM) {
            nResult = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, pc), bIsBigEndian);
        } else if (nMachine == XMACH_DEF::S_CPU_TYPE_ARM64) {
            nResult = read_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, pc), bIsBigEndian);
        } else if (nMachine == XMACH_DEF::S_CPU_TYPE_POWERPC) {
            nResult = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, srr0), bIsBigEndian);
        } else if (nMachine == XMACH_DEF::S_CPU_TYPE_POWERPC64) {
            nResult = read_uint64(nOffset + offsetof(XMACH_DEF::ppc_thread_state64_t, srr0), bIsBigEndian);
        } else if (nMachine == XMACH_DEF::S_CPU_TYPE_MC680x0) {
            nResult = read_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, pc), bIsBigEndian);
        }
    }

    return nResult;
}

XADDR XMACH::getBaseAddress()
{
    XADDR nResult = 0;

    QList<XMACH::SEGMENT_RECORD> list = getSegmentRecords();

    if (list.count() > 0) {
        if (list.at(0).bIs64) {
            if (list.at(0).s.segment64.flags == 0) {
                nResult = list.at(0).s.segment64.vmsize;
            }
        } else {
            if (list.at(0).s.segment32.flags == 0) {
                nResult = list.at(0).s.segment32.vmsize;
            }
        }
    }

    return nResult;
}

QList<XBinary::MAPMODE> XMACH::getMapModesList()
{
    QList<MAPMODE> listResult;

    listResult.append(MAPMODE_SEGMENTS);
    listResult.append(MAPMODE_SECTIONS);

    return listResult;
}

XBinary::_MEMORY_MAP XMACH::getMemoryMap(MAPMODE mapMode, PDSTRUCT *pPdStruct)
{
    Q_UNUSED(mapMode)

    XBinary::PDSTRUCT pdStructEmpty = {};

    if (!pPdStruct) {
        pdStructEmpty = XBinary::createPdStruct();
        pPdStruct = &pdStructEmpty;
    }

    _MEMORY_MAP result = {};

    qint32 nIndex = 0;

    result.mode = getMode();

    if (result.mode == MODE_64) {
        result.fileType = FT_MACHO64;
    } else {
        result.fileType = FT_MACHO32;
    }

    result.sArch = getArch();
    result.endian = getEndian();
    result.sType = getTypeAsString();
    result.nBinarySize = getSize();
    result.nModuleAddress = getModuleAddress();

    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(0, pPdStruct);

    qint64 nMaxOffset = 0;
    XADDR nMinAddress = 0;
    XADDR nMaxAddress = 0;

    bool bIs64 = is64();

    if ((mapMode == MAPMODE_UNKNOWN) || (mapMode == MAPMODE_SEGMENTS)) {
        QList<SEGMENT_RECORD> listSegmentRecords = getSegmentRecords(&listCommandRecords);
        qint32 nNumberOfSegments = listSegmentRecords.count();

        if (nNumberOfSegments) {
            if (nNumberOfSegments > 1) {
                if (bIs64) {
                    if (listSegmentRecords.at(0).s.segment64.flags) {
                        nMinAddress = listSegmentRecords.at(0).s.segment64.vmaddr;
                    } else {
                        nMinAddress = listSegmentRecords.at(1).s.segment64.vmaddr;
                    }
                } else {
                    if (listSegmentRecords.at(0).s.segment32.flags) {
                        nMinAddress = listSegmentRecords.at(0).s.segment32.vmaddr;
                    } else {
                        nMinAddress = listSegmentRecords.at(1).s.segment32.vmaddr;
                    }
                }
            }

            for (qint32 i = 0; i < nNumberOfSegments; i++) {
                QString sSegmentName;  // TODO Limit
                // TODO Align
                // TODO File size
                qint64 nFileOffset = 0;
                XADDR nVirtualAddress = 0;
                qint64 nFileSize = 0;
                qint64 nVirtualSize = 0;
                quint32 nFlags = 0;

                if (bIs64) {
                    QString _sSegmentName = _getFixedString(listSegmentRecords.at(i).s.segment64.segname, 16);

                    sSegmentName = _sSegmentName;
                    nFileOffset = listSegmentRecords.at(i).s.segment64.fileoff;
                    nVirtualAddress = listSegmentRecords.at(i).s.segment64.vmaddr;
                    nFileSize = listSegmentRecords.at(i).s.segment64.filesize;
                    nVirtualSize = listSegmentRecords.at(i).s.segment64.vmsize;
                    nFlags = listSegmentRecords.at(i).s.segment64.flags;
                } else {
                    QString _sSegmentName = _getFixedString(listSegmentRecords.at(i).s.segment32.segname, 16);

                    sSegmentName = _sSegmentName;
                    nFileOffset = listSegmentRecords.at(i).s.segment32.fileoff;
                    nVirtualAddress = listSegmentRecords.at(i).s.segment32.vmaddr;
                    nFileSize = listSegmentRecords.at(i).s.segment32.filesize;
                    nVirtualSize = listSegmentRecords.at(i).s.segment32.vmsize;
                    nFlags = listSegmentRecords.at(i).s.segment32.flags;
                }

                if (nFileSize) {
                    XBinary::_MEMORY_RECORD record = {};

                    record.filePart = FILEPART_SEGMENT;

                    record.sName = sSegmentName;
                    record.nAddress = nVirtualAddress;
                    record.nSize = nFileSize;
                    record.nOffset = nFileOffset;
                    record.nIndex = nIndex++;

                    result.listRecords.append(record);
                }

                if (nVirtualSize > nFileSize) {
                    XBinary::_MEMORY_RECORD record = {};

                    record.filePart = FILEPART_SEGMENT;
                    record.bIsVirtual = true;

                    record.sName = sSegmentName;
                    record.nAddress = nVirtualAddress + nFileSize;
                    record.nSize = nVirtualSize - nFileSize;
                    record.nOffset = -1;
                    record.nIndex = nIndex++;

                    if ((i == 0) && (nFlags == 0)) {
                        record.bIsInvisible = true;
                    }

                    result.listRecords.append(record);
                }

                nMaxOffset = qMax(nMaxOffset, nFileOffset + nFileSize);
                nMinAddress = qMin(nVirtualAddress, nMinAddress);
                nMaxAddress = qMax(nVirtualAddress + nVirtualSize, nMaxAddress);
            }
        }

        _handleOverlay(&result);
    } else if (mapMode == MAPMODE_SECTIONS) {
        // Started from 1
        QList<SECTION_RECORD> listSections = getSectionRecords(&listCommandRecords);
        qint32 nNumberOfSections = listSections.count();

        if (nNumberOfSections) {
            if (bIs64) {
                nMinAddress = listSections.at(0).s.section64.addr;
            } else {
                nMinAddress = listSections.at(0).s.section32.addr;
            }

            for (qint32 i = 0; i < nNumberOfSections; i++) {
                QString sSectionName;
                qint64 nFileOffset = 0;
                XADDR nVirtualAddress = 0;
                qint64 nFileSize = 0;
                qint64 nVirtualSize = 0;

                if (bIs64) {
                    QString _sSectiontName = _getFixedString(listSections.at(i).s.section64.sectname, 16);

                    sSectionName = _sSectiontName;
                    nFileOffset = listSections.at(i).s.section64.offset;
                    nVirtualAddress = listSections.at(i).s.section64.addr;
                    nFileSize = listSections.at(i).s.section64.size;
                    nVirtualSize = listSections.at(i).s.section64.size;
                } else {
                    QString _sSectiontName = _getFixedString(listSections.at(i).s.section32.sectname, 16);

                    sSectionName = _sSectiontName;
                    nFileOffset = listSections.at(i).s.section32.offset;
                    nVirtualAddress = listSections.at(i).s.section32.addr;
                    nFileSize = listSections.at(i).s.section32.size;
                    nVirtualSize = listSections.at(i).s.section32.size;
                }

                XBinary::_MEMORY_RECORD record = {};

                record.filePart = FILEPART_SEGMENT;

                record.sName = sSectionName;
                record.nAddress = nVirtualAddress;
                record.nSize = nFileSize;
                record.nOffset = nFileOffset;
                record.nIndex = nIndex++;

                result.listRecords.append(record);

                nMaxOffset = qMax(nMaxOffset, nFileOffset + nFileSize);
                nMinAddress = qMin(nVirtualAddress, nMinAddress);
                nMaxAddress = qMax(nVirtualAddress + nVirtualSize, nMaxAddress);
            }
        }
    }

    result.nImageSize = nMaxAddress - nMinAddress;
    result.nEntryPointAddress = getAddressOfEntryPoint(&result);

    return result;
}

QList<XMACH::LIBRARY_RECORD> XMACH::getLibraryRecords(qint32 nType)
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(nType);

    return getLibraryRecords(&listCommandRecords, nType);
}

QList<XMACH::LIBRARY_RECORD> XMACH::getLibraryRecords(QList<XMACH::COMMAND_RECORD> *pListCommandRecords, qint32 nType)
{
    QList<LIBRARY_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();

    QList<COMMAND_RECORD> listLibraryCommandRecords = getCommandRecords(nType, pListCommandRecords);

    qint32 nNumberOfCommands = listLibraryCommandRecords.count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        LIBRARY_RECORD record = _readLibraryRecord(listLibraryCommandRecords.at(i).nStructOffset, bIsBigEndian);

        listResult.append(record);
    }

    return listResult;
}

XMACH::LIBRARY_RECORD XMACH::getLibraryRecordByName(const QString &sName, QList<XMACH::LIBRARY_RECORD> *pListLibraryRecords)
{
    LIBRARY_RECORD result = {};

    qint32 nNumberOfLibraries = pListLibraryRecords->count();

    for (qint32 i = 0; i < nNumberOfLibraries; i++) {
        if (pListLibraryRecords->at(i).sName == sName) {
            result = pListLibraryRecords->at(i);

            break;
        }
    }

    return result;
}

bool XMACH::isLibraryRecordNamePresent(const QString &sName)
{
    QList<LIBRARY_RECORD> listLibraryRecords = getLibraryRecords();

    return isLibraryRecordNamePresent(sName, &listLibraryRecords);
}

bool XMACH::isLibraryRecordNamePresent(const QString &sName, QList<XMACH::LIBRARY_RECORD> *pListLibraryRecords)
{
    bool bResult = false;

    qint32 nNumberOfLibraries = pListLibraryRecords->count();

    for (qint32 i = 0; i < nNumberOfLibraries; i++) {
        if (pListLibraryRecords->at(i).sName == sName) {
            bResult = true;

            break;
        }
    }

    return bResult;
}

XMACH::LIBRARY_RECORD XMACH::_readLibraryRecord(qint64 nOffset, bool bIsBigEndian)
{
    LIBRARY_RECORD result = {};

    result.name = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, name), bIsBigEndian);

    result.nStructOffset = nOffset;
    result.nStructSize = read_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);
    result.sFullName = read_ansiString(nOffset + result.name);
    result.sName = result.sFullName.section("/", -1, -1);
    result.timestamp = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, timestamp), bIsBigEndian);
    result.current_version = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, current_version), bIsBigEndian);
    result.compatibility_version = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, compatibility_version), bIsBigEndian);
    result.nMaxStringSize = result.nStructSize - sizeof(XMACH_DEF::dylib_command) - 2;

    if (result.nMaxStringSize < result.sFullName.size()) {
        result.nMaxStringSize = 0;
    }

    return result;
}

QList<XMACH::FVM_LIBRARY_RECORD> XMACH::getFvmLibraryRecords(qint32 nType)
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(nType);

    return getFvmLibraryRecords(&listCommandRecords, nType);
}

QList<XMACH::FVM_LIBRARY_RECORD> XMACH::getFvmLibraryRecords(QList<XMACH::COMMAND_RECORD> *pListCommandRecords, qint32 nType)
{
    QList<FVM_LIBRARY_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();

    QList<COMMAND_RECORD> listLibraryCommandRecords = getCommandRecords(nType, pListCommandRecords);

    qint32 nNumberOfCommands = listLibraryCommandRecords.count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        FVM_LIBRARY_RECORD record = _readFvmLibraryRecord(listLibraryCommandRecords.at(i).nStructOffset, bIsBigEndian);

        listResult.append(record);
    }

    return listResult;
}

XMACH::FVM_LIBRARY_RECORD XMACH::getFvmLibraryRecordByName(const QString &sName, QList<XMACH::FVM_LIBRARY_RECORD> *pListLibraryRecords)
{
    FVM_LIBRARY_RECORD result = {};

    qint32 nNumberOfLibraries = pListLibraryRecords->count();

    for (qint32 i = 0; i < nNumberOfLibraries; i++) {
        if (pListLibraryRecords->at(i).sName == sName) {
            result = pListLibraryRecords->at(i);

            break;
        }
    }

    return result;
}

bool XMACH::isFvmLibraryRecordNamePresent(const QString &sName)
{
    QList<FVM_LIBRARY_RECORD> listLibraryRecords = getFvmLibraryRecords();

    return isFvmLibraryRecordNamePresent(sName, &listLibraryRecords);
}

bool XMACH::isFvmLibraryRecordNamePresent(const QString &sName, QList<XMACH::FVM_LIBRARY_RECORD> *pListLibraryRecords)
{
    bool bResult = false;

    qint32 nNumberOfLibraries = pListLibraryRecords->count();

    for (qint32 i = 0; i < nNumberOfLibraries; i++) {
        if (pListLibraryRecords->at(i).sName == sName) {
            bResult = true;

            break;
        }
    }

    return bResult;
}

XMACH::FVM_LIBRARY_RECORD XMACH::_readFvmLibraryRecord(qint64 nOffset, bool bIsBigEndian)
{
    FVM_LIBRARY_RECORD result = {};

    result.name = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::fvmlib, name), bIsBigEndian);

    result.nStructOffset = nOffset;
    result.nStructSize = read_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);
    result.sFullName = read_ansiString(nOffset + result.name);
    result.sName = result.sFullName.section("/", -1, -1);
    result.minor_version = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::fvmlib, minor_version), bIsBigEndian);
    result.header_addr = read_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::fvmlib, header_addr), bIsBigEndian);
    result.nMaxStringSize = result.nStructSize - sizeof(XMACH_DEF::fvmlib_command) - 2;

    if (result.nMaxStringSize < result.sFullName.size()) {
        result.nMaxStringSize = 0;
    }

    return result;
}

void XMACH::_setLibraryRecord_timestamp(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, timestamp), nValue, isBigEndian());
}

void XMACH::_setLibraryRecord_current_version(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, current_version), nValue, isBigEndian());
}

void XMACH::_setLibraryRecord_compatibility_version(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::dylib, compatibility_version), nValue, isBigEndian());
}

void XMACH::_setLibraryRecord_name(qint64 nOffset, const QString &sValue)
{
    bool bIsBigEndian = isBigEndian();
    LIBRARY_RECORD libraryRecord = _readLibraryRecord(nOffset, bIsBigEndian);

    if (libraryRecord.name == sizeof(XMACH_DEF::dylib_command)) {
        write_ansiStringFix(nOffset + sizeof(XMACH_DEF::dylib_command), libraryRecord.nStructSize - libraryRecord.name - 1, sValue);
    }
}

void XMACH::_setFvmLibraryRecord_minor_version(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::fvmlib, minor_version), nValue, isBigEndian());
}

void XMACH::_setFvmLibraryRecord_header_addr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + sizeof(XMACH_DEF::load_command) + offsetof(XMACH_DEF::fvmlib, header_addr), nValue, isBigEndian());
}

void XMACH::_setFvmLibraryRecord_name(qint64 nOffset, const QString &sValue)
{
    bool bIsBigEndian = isBigEndian();
    FVM_LIBRARY_RECORD libraryRecord = _readFvmLibraryRecord(nOffset, bIsBigEndian);

    if (libraryRecord.name == sizeof(XMACH_DEF::dylib_command)) {
        write_ansiStringFix(nOffset + sizeof(XMACH_DEF::dylib_command), libraryRecord.nStructSize - libraryRecord.name - 1, sValue);
    }
}

XMACH_DEF::segment_command XMACH::_read_segment_command(qint64 nOffset)
{
    return _read_segment_command(nOffset, isBigEndian());
}

XMACH_DEF::segment_command_64 XMACH::_read_segment_command_64(qint64 nOffset)
{
    return _read_segment_command_64(nOffset, isBigEndian());
}

QList<XMACH::SEGMENT_RECORD> XMACH::getSegmentRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getSegmentRecords(&listCommandRecords);
}

QList<XMACH::SEGMENT_RECORD> XMACH::getSegmentRecords(QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    QList<SEGMENT_RECORD> listResult;

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        QList<COMMAND_RECORD> listLCSegments = getCommandRecords(XMACH_DEF::S_LC_SEGMENT_64, pListCommandRecords);

        qint32 nNumberOfSegments = listLCSegments.count();

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            qint64 nOffset = listLCSegments.at(i).nStructOffset;

            SEGMENT_RECORD record = {};

            record.bIs64 = bIs64;
            record.nStructOffset = nOffset;
            record.s.segment64 = _read_segment_command_64(nOffset, bIsBigEndian);

            listResult.append(record);
        }
    } else {
        QList<COMMAND_RECORD> listLCSegments = getCommandRecords(XMACH_DEF::S_LC_SEGMENT, pListCommandRecords);

        qint32 nNumberOfSegments = listLCSegments.count();

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            qint64 nOffset = listLCSegments.at(i).nStructOffset;

            SEGMENT_RECORD record = {};

            record.bIs64 = bIs64;
            record.nStructOffset = nOffset;
            record.s.segment32 = _read_segment_command(nOffset, bIsBigEndian);

            listResult.append(record);
        }
    }

    return listResult;
}

XMACH_DEF::segment_command XMACH::_read_segment_command(qint64 nOffset, bool bIsBigEndian)
{
    XMACH_DEF::segment_command result = {};

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, cmdsize), bIsBigEndian);
    read_array(nOffset + offsetof(XMACH_DEF::segment_command, segname), result.segname, sizeof(result.segname));
    result.vmaddr = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, vmaddr), bIsBigEndian);
    result.vmsize = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, vmsize), bIsBigEndian);
    result.fileoff = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, fileoff), bIsBigEndian);
    result.filesize = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, filesize), bIsBigEndian);
    result.maxprot = read_int32(nOffset + offsetof(XMACH_DEF::segment_command, maxprot), bIsBigEndian);
    result.initprot = read_int32(nOffset + offsetof(XMACH_DEF::segment_command, initprot), bIsBigEndian);
    result.nsects = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, nsects), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, flags), bIsBigEndian);

    return result;
}

XMACH_DEF::segment_command_64 XMACH::_read_segment_command_64(qint64 nOffset, bool bIsBigEndian)
{
    XMACH_DEF::segment_command_64 result = {};

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, cmdsize), bIsBigEndian);
    read_array(nOffset + offsetof(XMACH_DEF::segment_command_64, segname), result.segname, sizeof(result.segname));
    result.vmaddr = read_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, vmaddr), bIsBigEndian);
    result.vmsize = read_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, vmsize), bIsBigEndian);
    result.fileoff = read_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, fileoff), bIsBigEndian);
    result.filesize = read_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, filesize), bIsBigEndian);
    result.maxprot = read_int32(nOffset + offsetof(XMACH_DEF::segment_command_64, maxprot), bIsBigEndian);
    result.initprot = read_int32(nOffset + offsetof(XMACH_DEF::segment_command_64, initprot), bIsBigEndian);
    result.nsects = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, nsects), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, flags), bIsBigEndian);

    return result;
}

void XMACH::_setSegment32_segname(qint64 nOffset, const QString &sValue)
{
    write_ansiStringFix(nOffset + offsetof(XMACH_DEF::segment_command, segname), 16, sValue);
}

void XMACH::_setSegment32_vmaddr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command, vmaddr), nValue, isBigEndian());
}

void XMACH::_setSegment32_vmsize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command, vmsize), nValue, isBigEndian());
}

void XMACH::_setSegment32_fileoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command, fileoff), nValue, isBigEndian());
}

void XMACH::_setSegment32_filesize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command, filesize), nValue, isBigEndian());
}

void XMACH::_setSegment32_maxprot(qint64 nOffset, qint32 nValue)
{
    write_int32(nOffset + offsetof(XMACH_DEF::segment_command, maxprot), nValue, isBigEndian());
}

void XMACH::_setSegment32_initprot(qint64 nOffset, qint32 nValue)
{
    write_int32(nOffset + offsetof(XMACH_DEF::segment_command, initprot), nValue, isBigEndian());
}

void XMACH::_setSegment32_nsects(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command, nsects), nValue, isBigEndian());
}

void XMACH::_setSegment32_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command, flags), nValue, isBigEndian());
}

void XMACH::_setSegment64_segname(qint64 nOffset, const QString &sValue)
{
    write_ansiStringFix(nOffset + offsetof(XMACH_DEF::segment_command_64, segname), 16, sValue);
}

void XMACH::_setSegment64_vmaddr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, vmaddr), nValue, isBigEndian());
}

void XMACH::_setSegment64_vmsize(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, vmsize), nValue, isBigEndian());
}

void XMACH::_setSegment64_fileoff(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, fileoff), nValue, isBigEndian());
}

void XMACH::_setSegment64_filesize(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::segment_command_64, filesize), nValue, isBigEndian());
}

void XMACH::_setSegment64_maxprot(qint64 nOffset, qint32 nValue)
{
    write_int32(nOffset + offsetof(XMACH_DEF::segment_command_64, maxprot), nValue, isBigEndian());
}

void XMACH::_setSegment64_initprot(qint64 nOffset, qint32 nValue)
{
    write_int32(nOffset + offsetof(XMACH_DEF::segment_command_64, initprot), nValue, isBigEndian());
}

void XMACH::_setSegment64_nsects(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, nsects), nValue, isBigEndian());
}

void XMACH::_setSegment64_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, flags), nValue, isBigEndian());
}

QList<XMACH::SECTION_RECORD> XMACH::getSectionRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getSectionRecords(&listCommandRecords);
}

QList<XMACH::SECTION_RECORD> XMACH::getSectionRecords(QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    QList<SECTION_RECORD> listResult;

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        QList<COMMAND_RECORD> listLCSegments = getCommandRecords(XMACH_DEF::S_LC_SEGMENT_64, pListCommandRecords);

        qint32 nNumberOfSegments = listLCSegments.count();

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            qint64 nOffset = listLCSegments.at(i).nStructOffset;
            qint32 nNumberOfSections = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, nsects), bIsBigEndian);

            if (nNumberOfSections & 0xFFFFFF00) {
                nNumberOfSections = 0;
            }

            nNumberOfSections = (qint32)qMin((qint64)nNumberOfSections, qMax(listLCSegments.at(i).nSize - (qint64)sizeof(XMACH_DEF::segment_command_64), (qint64)0) /
                                                                            (qint64)sizeof(XMACH_DEF::section_64));

            nOffset += sizeof(XMACH_DEF::segment_command_64);

            for (qint32 j = 0; j < nNumberOfSections; j++) {
                SECTION_RECORD record = {};

                record.bIs64 = bIs64;
                record.nStructOffset = nOffset;
                record.s.section64 = _read_section_64(nOffset, bIsBigEndian);

                listResult.append(record);

                nOffset += sizeof(XMACH_DEF::section_64);
            }
        }
    } else {
        QList<COMMAND_RECORD> listLCSegments = getCommandRecords(XMACH_DEF::S_LC_SEGMENT, pListCommandRecords);

        qint32 nNumberOfSegments = listLCSegments.count();

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            qint64 nOffset = listLCSegments.at(i).nStructOffset;
            qint32 nNumberOfSections = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, nsects), bIsBigEndian);

            if (nNumberOfSections & 0xFFFFFF00) {
                nNumberOfSections = 0;
            }

            nNumberOfSections = (qint32)qMin((qint64)nNumberOfSections, qMax(listLCSegments.at(i).nSize - (qint64)sizeof(XMACH_DEF::segment_command), (qint64)0) /
                                                                            (qint64)sizeof(XMACH_DEF::section));

            nOffset += sizeof(XMACH_DEF::segment_command);

            for (qint32 j = 0; j < nNumberOfSections; j++) {
                SECTION_RECORD record = {};

                record.bIs64 = bIs64;
                record.nStructOffset = nOffset;
                record.s.section32 = _read_section(nOffset, bIsBigEndian);

                listResult.append(record);

                nOffset += sizeof(XMACH_DEF::section);
            }
        }
    }

    return listResult;
}

XMACH_DEF::section XMACH::_read_section(qint64 nOffset, bool bIsBigEndian)
{
    XMACH_DEF::section result = {};

    read_array(nOffset + offsetof(XMACH_DEF::section, sectname), result.sectname, sizeof(result.sectname));
    read_array(nOffset + offsetof(XMACH_DEF::section, segname), result.segname, sizeof(result.segname));
    result.addr = read_uint32(nOffset + offsetof(XMACH_DEF::section, addr), bIsBigEndian);
    result.size = read_uint32(nOffset + offsetof(XMACH_DEF::section, size), bIsBigEndian);
    result.offset = read_uint32(nOffset + offsetof(XMACH_DEF::section, offset), bIsBigEndian);
    result.align = read_uint32(nOffset + offsetof(XMACH_DEF::section, align), bIsBigEndian);
    result.reloff = read_uint32(nOffset + offsetof(XMACH_DEF::section, reloff), bIsBigEndian);
    result.nreloc = read_uint32(nOffset + offsetof(XMACH_DEF::section, nreloc), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::section, flags), bIsBigEndian);
    result.reserved1 = read_uint32(nOffset + offsetof(XMACH_DEF::section, reserved1), bIsBigEndian);
    result.reserved2 = read_uint32(nOffset + offsetof(XMACH_DEF::section, reserved2), bIsBigEndian);

    return result;
}

XMACH_DEF::section_64 XMACH::_read_section_64(qint64 nOffset, bool bIsBigEndian)
{
    XMACH_DEF::section_64 result = {};

    read_array(nOffset + offsetof(XMACH_DEF::section_64, sectname), result.sectname, sizeof(result.sectname));
    read_array(nOffset + offsetof(XMACH_DEF::section_64, segname), result.segname, sizeof(result.segname));
    result.addr = read_uint64(nOffset + offsetof(XMACH_DEF::section_64, addr), bIsBigEndian);
    result.size = read_uint64(nOffset + offsetof(XMACH_DEF::section_64, size), bIsBigEndian);
    result.offset = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, offset), bIsBigEndian);
    result.align = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, align), bIsBigEndian);
    result.reloff = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, reloff), bIsBigEndian);
    result.nreloc = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, nreloc), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, flags), bIsBigEndian);
    result.reserved1 = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, reserved1), bIsBigEndian);
    result.reserved2 = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, reserved2), bIsBigEndian);
    result.reserved3 = read_uint32(nOffset + offsetof(XMACH_DEF::section_64, reserved3), bIsBigEndian);

    return result;
}

void XMACH::_setSection32_sectname(qint64 nOffset, const QString &sValue)
{
    write_ansiStringFix(nOffset + offsetof(XMACH_DEF::section, sectname), 16, sValue);
}

void XMACH::_setSection32_segname(qint64 nOffset, const QString &sValue)
{
    write_ansiStringFix(nOffset + offsetof(XMACH_DEF::section, segname), 16, sValue);
}

void XMACH::_setSection32_addr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, addr), nValue, isBigEndian());
}

void XMACH::_setSection32_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, size), nValue, isBigEndian());
}

void XMACH::_setSection32_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, offset), nValue, isBigEndian());
}

void XMACH::_setSection32_align(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, align), nValue, isBigEndian());
}

void XMACH::_setSection32_reloff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, reloff), nValue, isBigEndian());
}

void XMACH::_setSection32_nreloc(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, nreloc), nValue, isBigEndian());
}

void XMACH::_setSection32_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, flags), nValue, isBigEndian());
}

void XMACH::_setSection32_reserved1(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, reserved1), nValue, isBigEndian());
}

void XMACH::_setSection32_reserved2(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section, reserved2), nValue, isBigEndian());
}

void XMACH::_setSection64_sectname(qint64 nOffset, const QString &sValue)
{
    write_ansiStringFix(nOffset + offsetof(XMACH_DEF::section_64, sectname), 16, sValue);
}

void XMACH::_setSection64_segname(qint64 nOffset, const QString &sValue)
{
    write_ansiStringFix(nOffset + offsetof(XMACH_DEF::section_64, segname), 16, sValue);
}

void XMACH::_setSection64_addr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::section_64, addr), nValue, isBigEndian());
}

void XMACH::_setSection64_size(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::section_64, size), nValue, isBigEndian());
}

void XMACH::_setSection64_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, offset), nValue, isBigEndian());
}

void XMACH::_setSection64_align(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, align), nValue, isBigEndian());
}

void XMACH::_setSection64_reloff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, reloff), nValue, isBigEndian());
}

void XMACH::_setSection64_nreloc(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, nreloc), nValue, isBigEndian());
}

void XMACH::_setSection64_flags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, flags), nValue, isBigEndian());
}

void XMACH::_setSection64_reserved1(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, reserved1), nValue, isBigEndian());
}

void XMACH::_setSection64_reserved2(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, reserved2), nValue, isBigEndian());
}

void XMACH::_setSection64_reserved3(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::section_64, reserved3), nValue, isBigEndian());
}

qint64 XMACH::getSegmentHeaderSize()
{
    qint64 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = sizeof(XMACH_DEF::segment_command_64);
    } else {
        nResult = sizeof(XMACH_DEF::segment_command);
    }

    return nResult;
}

quint32 XMACH::getNumberOfSections()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getNumberOfSections(&listCommandRecords);
}

quint32 XMACH::getNumberOfSections(QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    quint32 nResult = 0;

    bool bIs64 = is64();
    bool bIsBigEndian = isBigEndian();

    if (bIs64) {
        QList<COMMAND_RECORD> listLCSegments = getCommandRecords(XMACH_DEF::S_LC_SEGMENT_64, pListCommandRecords);

        qint32 nNumberOfSegments = listLCSegments.count();

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            qint64 nOffset = listLCSegments.at(i).nStructOffset;
            qint32 nNumberOfSections = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command_64, nsects), bIsBigEndian);

            nResult += nNumberOfSections;
        }
    } else {
        QList<COMMAND_RECORD> listLCSegments = getCommandRecords(XMACH_DEF::S_LC_SEGMENT, pListCommandRecords);

        qint32 nNumberOfSegments = listLCSegments.count();

        for (qint32 i = 0; i < nNumberOfSegments; i++) {
            qint64 nOffset = listLCSegments.at(i).nStructOffset;
            qint32 nNumberOfSections = read_uint32(nOffset + offsetof(XMACH_DEF::segment_command, nsects), bIsBigEndian);

            nResult += nNumberOfSections;
        }
    }

    return nResult;
}

bool XMACH::isSectionNamePresent(const QString &sName)
{
    QList<SECTION_RECORD> listSections = getSectionRecords();

    return isSectionNamePresent(sName, &listSections);
}

bool XMACH::isSectionNamePresent(const QString &sName, QList<XMACH::SECTION_RECORD> *pListSectionRecords)
{
    return (getSectionNumber(sName, pListSectionRecords) != -1);
}

qint32 XMACH::getSectionNumber(const QString &sName, QList<XMACH::SECTION_RECORD> *pListSectionRecords)
{
    qint32 nResult = -1;

    qint32 nNumberOfSections = pListSectionRecords->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        QString _sName = _getFixedString(pListSectionRecords->at(i).s.section32.sectname, 16);  // section/section_64 share the sectname offset
        if (_sName.size() > 16) {
            _sName.resize(16);
        }
        if (_sName == sName) {
            nResult = i;

            break;
        }
    }

    return nResult;
}

qint32 XMACH::getSectionNumber(const QString &sName)
{
    QList<SECTION_RECORD> listSectionRecords = getSectionRecords();

    return getSectionNumber(sName, &listSectionRecords);
}

qint64 XMACH::getSectionHeaderSize()
{
    qint64 nResult = 0;

    bool bIs64 = is64();

    if (bIs64) {
        nResult = sizeof(XMACH_DEF::section_64);
    } else {
        nResult = sizeof(XMACH_DEF::section);
    }

    return nResult;
}

quint32 XMACH::getSectionFileOffset(quint32 nIndex, QList<SECTION_RECORD> *pListSectionRecords)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionRecords->count()) {
        if (pListSectionRecords->at(nIndex).bIs64) {
            nResult = pListSectionRecords->at(nIndex).s.section64.offset;
        } else {
            nResult = pListSectionRecords->at(nIndex).s.section32.offset;
        }
    }

    return nResult;
}

quint32 XMACH::getSectionFileSize(quint32 nIndex, QList<SECTION_RECORD> *pListSectionRecords)
{
    quint32 nResult = 0;

    if (nIndex < (quint32)pListSectionRecords->count()) {
        if (pListSectionRecords->at(nIndex).bIs64) {
            nResult = pListSectionRecords->at(nIndex).s.section64.size;
        } else {
            nResult = pListSectionRecords->at(nIndex).s.section32.size;
        }
    }

    return nResult;
}

QList<QString> XMACH::getSectionNames(QList<SECTION_RECORD> *pListSectionRecords)
{
    QList<QString> listResult;

    qint32 nNumberOfSections = pListSectionRecords->count();

    for (qint32 i = 0; i < nNumberOfSections; i++) {
        QString sString;

        if (pListSectionRecords->at(i).bIs64) {
            sString = _getFixedString(pListSectionRecords->at(i).s.section64.sectname, 16);
        } else {
            sString = _getFixedString(pListSectionRecords->at(i).s.section32.sectname, 16);
        }

        listResult.append(sString);
    }

    return listResult;
}

bool XMACH::isSegmentNamePresent(const QString &sName)
{
    QList<SEGMENT_RECORD> listSegmentRecords = getSegmentRecords();

    return isSegmentNamePresent(sName, &listSegmentRecords);
}

bool XMACH::isSegmentNamePresent(const QString &sName, QList<XMACH::SEGMENT_RECORD> *pListSegmentRecords)
{
    return (getSegmentNumber(sName, pListSegmentRecords) != -1);
}

qint32 XMACH::getSegmentNumber(const QString &sName, QList<XMACH::SEGMENT_RECORD> *pListSegmentRecords)
{
    qint32 nResult = -1;

    qint32 nNumberOfSegments = pListSegmentRecords->count();

    for (qint32 i = 0; i < nNumberOfSegments; i++) {
        QString _sName = _getFixedString(pListSegmentRecords->at(i).s.segment32.segname, 16);  // segment_command/_64 share the segname offset
        if (_sName.size() > 16) {
            _sName.resize(16);
        }
        if (_sName == sName) {
            nResult = i;

            break;
        }
    }

    return nResult;
}

qint32 XMACH::getSegmentNumber(const QString &sName)
{
    QList<SEGMENT_RECORD> listSegmentRecords = getSegmentRecords();

    return getSegmentNumber(sName, &listSegmentRecords);
}

quint32 XMACH::getLibraryCurrentVersion(const QString &sName, QList<XMACH::LIBRARY_RECORD> *pListLibraryRecords)
{
    return getLibraryRecordByName(sName, pListLibraryRecords).current_version;
}

XMACH_DEF::dyld_info_command XMACH::get_dyld_info_command()
{
    XMACH_DEF::dyld_info_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_DYLD_INFO_ONLY, 0);

    if (nOffset == -1) {
        nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_DYLD_INFO, 0);
    }

    if (nOffset != -1) {
        result = _read_dyld_info_command(nOffset);
    }

    return result;
}

XMACH_DEF::dyld_info_command XMACH::_read_dyld_info_command(qint64 nOffset)
{
    XMACH_DEF::dyld_info_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, cmdsize), bIsBigEndian);
    result.rebase_off = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, rebase_off), bIsBigEndian);
    result.rebase_size = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, rebase_size), bIsBigEndian);
    result.bind_off = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, bind_off), bIsBigEndian);
    result.bind_size = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, bind_size), bIsBigEndian);
    result.weak_bind_off = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, weak_bind_off), bIsBigEndian);
    result.weak_bind_size = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, weak_bind_size), bIsBigEndian);
    result.lazy_bind_off = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, lazy_bind_off), bIsBigEndian);
    result.lazy_bind_size = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, lazy_bind_size), bIsBigEndian);
    result.export_off = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, export_off), bIsBigEndian);
    result.export_size = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, export_size), bIsBigEndian);

    return result;
}

qint64 XMACH::get_dyld_info_command_size()
{
    return sizeof(XMACH_DEF::dyld_info_command);
}

void XMACH::_set_dyld_info_command_rebase_off(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, rebase_off), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_rebase_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, rebase_size), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_bind_off(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, bind_off), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_bind_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, bind_size), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_weak_bind_off(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, weak_bind_off), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_weak_bind_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, weak_bind_size), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_lazy_bind_off(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, lazy_bind_off), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_lazy_bind_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, lazy_bind_size), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_export_off(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, export_off), nValue, isBigEndian());
}

void XMACH::_set_dyld_info_command_export_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dyld_info_command, export_size), nValue, isBigEndian());
}

QString XMACH::getModuleUUID()
{
    QString sResult;

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_UUID, 0);

    if (nOffset != -1) {
        sResult = read_UUID_bytes(nOffset + offsetof(XMACH_DEF::uuid_command, uuid));
    }

    return sResult;
}

void XMACH::setModuleUUID(const QString &sValue)
{
    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_UUID, 0);

    if (nOffset != -1) {
        write_UUID_bytes(nOffset + offsetof(XMACH_DEF::uuid_command, uuid), sValue);
    }
}

QString XMACH::getLoadDylinker()
{
    QString sResult;

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_LOAD_DYLINKER, 0);

    if (nOffset != -1) {
        qint64 nStringOffset = read_uint32(nOffset + offsetof(XMACH_DEF::dylinker_command, name), isBigEndian());

        sResult = read_ansiString(nOffset + nStringOffset);
    }

    return sResult;
}

void XMACH::setLoadDylinker(const QString &sValue)
{
    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_LOAD_DYLINKER, 0);

    if (nOffset != -1) {
        XMACH_DEF::dylinker_command dylinker = _read_dylinker_command(nOffset);

        if (dylinker.name == sizeof(XMACH_DEF::dylinker_command)) {
            write_ansiStringFix(nOffset + dylinker.name, dylinker.cmdsize - dylinker.name - 1, sValue);
        }
    }
}

QString XMACH::getRPath()
{
    QString sResult;

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_RPATH, 0);

    if (nOffset != -1) {
        qint64 nStringOffset = read_uint32(nOffset + offsetof(XMACH_DEF::rpath_command, path), isBigEndian());

        sResult = read_ansiString(nOffset + nStringOffset);
    }

    return sResult;
}

void XMACH::setRPath(const QString &sValue)
{
    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_RPATH, 0);

    if (nOffset != -1) {
        XMACH_DEF::rpath_command rpath = _read_rpath_command(nOffset);

        if (rpath.path == sizeof(XMACH_DEF::rpath_command)) {
            write_ansiStringFix(nOffset + rpath.path, rpath.cmdsize - rpath.path - 1, sValue);
        }
    }
}

XMACH_DEF::symtab_command XMACH::get_symtab_command()
{
    XMACH_DEF::symtab_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_SYMTAB, 0);

    if (nOffset != -1) {
        result = _read_symtab_command(nOffset);
    }

    return result;
}

XMACH_DEF::symtab_command XMACH::_read_symtab_command(qint64 nOffset)
{
    XMACH_DEF::symtab_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, cmdsize), bIsBigEndian);
    result.symoff = read_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, symoff), bIsBigEndian);
    result.nsyms = read_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, nsyms), bIsBigEndian);
    result.stroff = read_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, stroff), bIsBigEndian);
    result.strsize = read_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, strsize), bIsBigEndian);

    return result;
}

qint64 XMACH::get_symtab_command_size()
{
    return sizeof(XMACH_DEF::symtab_command);
}

void XMACH::_set_symtab_command_symoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, symoff), nValue, isBigEndian());
}

void XMACH::_set_symtab_command_nsyms(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, nsyms), nValue, isBigEndian());
}

void XMACH::_set_symtab_command_stroff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, stroff), nValue, isBigEndian());
}

void XMACH::_set_symtab_command_strsize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::symtab_command, strsize), nValue, isBigEndian());
}

XMACH_DEF::dysymtab_command XMACH::get_dysymtab_command()
{
    XMACH_DEF::dysymtab_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_DYSYMTAB, 0);

    if (nOffset != -1) {
        result = _read_dysymtab_command(nOffset);
    }

    return result;
}

XMACH_DEF::dysymtab_command XMACH::_read_dysymtab_command(qint64 nOffset)
{
    XMACH_DEF::dysymtab_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, cmdsize), bIsBigEndian);
    result.ilocalsym = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, ilocalsym), bIsBigEndian);
    result.nlocalsym = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nlocalsym), bIsBigEndian);
    result.iextdefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, iextdefsym), bIsBigEndian);
    result.nextdefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nextdefsym), bIsBigEndian);
    result.iundefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, iundefsym), bIsBigEndian);
    result.nundefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nundefsym), bIsBigEndian);
    result.tocoff = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, tocoff), bIsBigEndian);
    result.ntoc = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, ntoc), bIsBigEndian);
    result.modtaboff = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, modtaboff), bIsBigEndian);
    result.nmodtab = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nmodtab), bIsBigEndian);
    result.extrefsymoff = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, extrefsymoff), bIsBigEndian);
    result.nextrefsyms = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nextrefsyms), bIsBigEndian);
    result.indirectsymoff = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, indirectsymoff), bIsBigEndian);
    result.nindirectsyms = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nindirectsyms), bIsBigEndian);
    result.extreloff = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, extreloff), bIsBigEndian);
    result.nextrel = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nextrel), bIsBigEndian);
    result.locreloff = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, locreloff), bIsBigEndian);
    result.nlocrel = read_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nlocrel), bIsBigEndian);

    return result;
}

qint64 XMACH::get_dysymtab_command_size()
{
    return sizeof(XMACH_DEF::dysymtab_command);
}

void XMACH::_set_dysymtab_command_ilocalsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, ilocalsym), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nlocalsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nlocalsym), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_iextdefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, iextdefsym), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nextdefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nextdefsym), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_iundefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, iundefsym), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nundefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nundefsym), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_tocoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, tocoff), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_ntoc(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, ntoc), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_modtaboff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, modtaboff), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nmodtab(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nmodtab), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_extrefsymoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, extrefsymoff), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nextrefsyms(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nextrefsyms), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_indirectsymoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, indirectsymoff), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nindirectsyms(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nindirectsyms), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_extreloff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, extreloff), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nextrel(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nextrel), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_locreloff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, locreloff), nValue, isBigEndian());
}

void XMACH::_set_dysymtab_command_nlocrel(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dysymtab_command, nlocrel), nValue, isBigEndian());
}

XMACH_DEF::version_min_command XMACH::get_version_min_command()  // TODO Iphone!!!
{
    XMACH_DEF::version_min_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_VERSION_MIN_MACOSX, 0);

    if (nOffset != -1) {
        result = _read_version_min_command(nOffset);
    }

    return result;
}

XMACH_DEF::version_min_command XMACH::_read_version_min_command(qint64 nOffset)
{
    XMACH_DEF::version_min_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::version_min_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::version_min_command, cmdsize), bIsBigEndian);
    result.version = read_uint32(nOffset + offsetof(XMACH_DEF::version_min_command, version), bIsBigEndian);
    result.sdk = read_uint32(nOffset + offsetof(XMACH_DEF::version_min_command, sdk), bIsBigEndian);

    return result;
}

XMACH_DEF::build_version_command XMACH::_read_build_version_command(qint64 nOffset)
{
    XMACH_DEF::build_version_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, cmdsize), bIsBigEndian);
    result.platform = read_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, platform), bIsBigEndian);
    result.minos = read_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, minos), bIsBigEndian);
    result.sdk = read_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, sdk), bIsBigEndian);
    result.ntools = read_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, ntools), bIsBigEndian);

    return result;
}

qint64 XMACH::get_version_min_command_size()
{
    return sizeof(XMACH_DEF::version_min_command);
}

void XMACH::_set_version_min_command_version(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::version_min_command, version), nValue, isBigEndian());
}

void XMACH::_set_version_min_command_sdk(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::version_min_command, sdk), nValue, isBigEndian());
}

qint64 XMACH::get_build_version_command_size()
{
    return sizeof(XMACH_DEF::build_version_command);
}

void XMACH::_set_build_version_command_platform(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, platform), nValue, isBigEndian());
}

void XMACH::_set_build_version_command_minos(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, minos), nValue, isBigEndian());
}

void XMACH::_set_build_version_command_sdk(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, sdk), nValue, isBigEndian());
}

void XMACH::_set_build_version_command_ntools(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::build_version_command, ntools), nValue, isBigEndian());
}

quint64 XMACH::getSourceVersion()
{
    quint64 nResult = 0;

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_SOURCE_VERSION, 0);

    if (nOffset != -1) {
        nResult = read_uint64(nOffset + offsetof(XMACH_DEF::source_version_command, version), isBigEndian());
    }

    return nResult;
}

void XMACH::setSourceVersion(quint64 nValue)
{
    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_SOURCE_VERSION, 0);

    if (nOffset != -1) {
        write_uint64(nOffset + offsetof(XMACH_DEF::source_version_command, version), nValue, isBigEndian());
    }
}

qint64 XMACH::get_source_version_command_size()
{
    return sizeof(XMACH_DEF::source_version_command);
}

void XMACH::_set_encryption_info_command_64_cryptoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cryptoff), nValue, isBigEndian());
}

void XMACH::_set_encryption_info_command_64_cryptsize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cryptsize), nValue, isBigEndian());
}

void XMACH::_set_encryption_info_command_64_cryptid(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cryptid), nValue, isBigEndian());
}

void XMACH::_set_encryption_info_command_64_pad(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, pad), nValue, isBigEndian());
}

qint64 XMACH::get_encryption_info_command_size()
{
    return sizeof(XMACH_DEF::encryption_info_command);
}

qint64 XMACH::get_encryption_info_command_64_size()
{
    return sizeof(XMACH_DEF::encryption_info_command_64);
}

void XMACH::_set_linkedit_data_command_dataoff(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::linkedit_data_command, dataoff), nValue, isBigEndian());
}

void XMACH::_set_linkedit_data_command_datasize(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::linkedit_data_command, datasize), nValue, isBigEndian());
}

qint64 XMACH::get_linkedit_data_command_size()
{
    return sizeof(XMACH_DEF::linkedit_data_command);
}

void XMACH::_set_entry_point_command_entryoff(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::entry_point_command, entryoff), nValue, isBigEndian());
}

void XMACH::_set_entry_point_command_stacksize(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::entry_point_command, stacksize), nValue, isBigEndian());
}

qint64 XMACH::get_entry_point_command_size()
{
    return sizeof(XMACH_DEF::entry_point_command);
}

void XMACH::_set_unix_thread_command_flavor(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::unix_thread_command, flavor), nValue, isBigEndian());
}

void XMACH::_set_unix_thread_command_count(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::unix_thread_command, count), nValue, isBigEndian());
}

qint64 XMACH::get_unix_thread_command_size()
{
    return sizeof(XMACH_DEF::unix_thread_command);
}

void XMACH::_set_x86_thread_state32_t_eax(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eax), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_ebx(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ebx), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_ecx(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ecx), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_edx(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, edx), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_edi(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, edi), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_esi(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, esi), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_ebp(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ebp), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_esp(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, esp), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_ss(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ss), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_eflags(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eflags), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_eip(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eip), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_cs(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, cs), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_ds(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ds), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_es(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, es), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_fs(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, fs), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state32_t_gs(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, gs), nValue, isBigEndian());
}

qint64 XMACH::get_x86_thread_state32_t_size()
{
    return sizeof(XMACH_DEF::x86_thread_state32_t);
}

void XMACH::_set_x86_thread_state64_t_rax(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rax), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rbx(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rbx), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rcx(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rcx), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rdx(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rdx), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rdi(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rdi), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rsi(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rsi), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rbp(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rbp), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rsp(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rsp), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r8(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r8), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r9(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r9), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r10(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r10), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r11(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r11), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r12(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r12), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r13(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r13), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r14(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r14), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_r15(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r15), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rip(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rip), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_rflags(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rflags), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_cs(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, cs), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_fs(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, fs), nValue, isBigEndian());
}

void XMACH::_set_x86_thread_state64_t_gs(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, gs), nValue, isBigEndian());
}

qint64 XMACH::get_x86_thread_state64_t_size()
{
    return sizeof(XMACH_DEF::x86_thread_state64_t);
}

void XMACH::_set_ppc_thread_state32_t_srr0(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, srr0), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_srr1(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, srr1), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_r(qint64 nOffset, quint32 nValue, qint32 nIndex)
{
    if (nIndex < 32) {
        write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, r) + sizeof(quint32) * nIndex, nValue, isBigEndian());
    }
}

void XMACH::_set_ppc_thread_state32_t_ct(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, ct), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_xer(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, xer), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_lr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, lr), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_ctr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, ctr), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_mq(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, mq), nValue, isBigEndian());
}

void XMACH::_set_ppc_thread_state32_t_vrsave(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, vrsave), nValue, isBigEndian());
}

qint64 XMACH::get_ppc_thread_state32_t_size()
{
    return sizeof(XMACH_DEF::ppc_thread_state32_t);
}

void XMACH::_set_arm_thread_state32_t_r(qint64 nOffset, quint32 nValue, qint32 nIndex)
{
    if (nIndex < 13) {
        write_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, r) + sizeof(quint32) * nIndex, nValue, isBigEndian());
    }
}

void XMACH::_set_arm_thread_state32_t_sp(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, sp), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state32_t_lr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, lr), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state32_t_pc(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, pc), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state32_t_cpsr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, cpsr), nValue, isBigEndian());
}

qint64 XMACH::get_arm_thread_state32_t_size()
{
    return sizeof(XMACH_DEF::arm_thread_state32_t);
}

void XMACH::_set_m68k_thread_state32_t_dreg(qint64 nOffset, quint32 nValue, qint32 nIndex)
{
    if (nIndex < 8) {
        write_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, dreg) + sizeof(quint32) * nIndex, nValue, isBigEndian());
    }
}

void XMACH::_set_m68k_thread_state32_t_areg(qint64 nOffset, quint32 nValue, qint32 nIndex)
{
    if (nIndex < 8) {
        write_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, areg) + sizeof(quint32) * nIndex, nValue, isBigEndian());
    }
}

void XMACH::_set_m68k_thread_state32_t_pad0(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, pad0), nValue, isBigEndian());
}

void XMACH::_set_m68k_thread_state32_t_sr(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, sr), nValue, isBigEndian());
}

void XMACH::_set_m68k_thread_state32_t_pc(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, pc), nValue, isBigEndian());
}

qint64 XMACH::get_m68k_thread_state32_t_size()
{
    return sizeof(XMACH_DEF::m68k_thread_state32_t);
}

void XMACH::_set_arm_thread_state64_t_x(qint64 nOffset, quint64 nValue, qint32 nIndex)
{
    if (nIndex < 29) {
        write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, x) + sizeof(quint64) * nIndex, nValue, isBigEndian());
    }
}

void XMACH::_set_arm_thread_state64_t_fp(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, fp), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state64_t_lr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, lr), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state64_t_sp(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, sp), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state64_t_pc(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, pc), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state64_t_cpsr(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, cpsr), nValue, isBigEndian());
}

void XMACH::_set_arm_thread_state64_t_pad(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, pad), nValue, isBigEndian());
}

qint64 XMACH::get_arm_thread_state64_t_size()
{
    return sizeof(XMACH_DEF::arm_thread_state64_t);
}

void XMACH::_set_nlist_n_strx(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::nlist, n_strx), nValue, isBigEndian());
}

void XMACH::_set_nlist_n_type(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XMACH_DEF::nlist, n_type), nValue);
}

void XMACH::_set_nlist_n_sect(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XMACH_DEF::nlist, n_sect), nValue);
}

void XMACH::_set_nlist_n_desc(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XMACH_DEF::nlist, n_desc), nValue, isBigEndian());
}

void XMACH::_set_nlist_n_value(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::nlist, n_value), nValue, isBigEndian());
}

qint64 XMACH::get_nlist_size()
{
    return sizeof(XMACH_DEF::nlist);
}

void XMACH::_set_nlist_64_n_strx(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::nlist_64, n_strx), nValue, isBigEndian());
}

void XMACH::_set_nlist_64_n_type(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XMACH_DEF::nlist_64, n_type), nValue);
}

void XMACH::_set_nlist_64_n_sect(qint64 nOffset, quint8 nValue)
{
    write_uint8(nOffset + offsetof(XMACH_DEF::nlist_64, n_sect), nValue);
}

void XMACH::_set_nlist_64_n_desc(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XMACH_DEF::nlist_64, n_desc), nValue, isBigEndian());
}

void XMACH::_set_nlist_64_n_value(qint64 nOffset, quint64 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::nlist_64, n_value), nValue, isBigEndian());
}

qint64 XMACH::get_nlist_64_size()
{
    return sizeof(XMACH_DEF::nlist_64);
}

qint64 XMACH::get_nlist_MODE_size()
{
    qint64 nResult = 0;

    if (is64()) {
        nResult = get_nlist_64_size();
    } else {
        nResult = get_nlist_size();
    }

    return nResult;
}

void XMACH::_set_data_in_code_entry_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::data_in_code_entry, offset), nValue, isBigEndian());
}

void XMACH::_set_data_in_code_entry_length(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XMACH_DEF::data_in_code_entry, length), nValue, isBigEndian());
}

void XMACH::_set_data_in_code_entry_kind(qint64 nOffset, quint16 nValue)
{
    write_uint16(nOffset + offsetof(XMACH_DEF::data_in_code_entry, kind), nValue, isBigEndian());
}

qint64 XMACH::get_data_in_code_entry_size()
{
    return sizeof(XMACH_DEF::data_in_code_entry);
}

void XMACH::_set_dylib_module_module_name(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, module_name), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_iextdefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, iextdefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_nextdefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nextdefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_irefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, irefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_nrefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nrefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_ilocalsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, ilocalsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_nlocalsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nlocalsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_iextrel(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, iextrel), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_nextrel(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nextrel), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_iinit_iterm(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, iinit_iterm), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_ninit_nterm(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, ninit_nterm), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_objc_module_info_addr(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, objc_module_info_addr), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_objc_module_info_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, objc_module_info_size), nValue, isBigEndian());
}

qint64 XMACH::get_dylib_module_size()
{
    return sizeof(XMACH_DEF::dylib_module);
}

void XMACH::_set_dylib_module_64_module_name(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, module_name), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_iextdefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, iextdefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_nextdefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nextdefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_irefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, irefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_nrefsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nrefsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_ilocalsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, ilocalsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_nlocalsym(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nlocalsym), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_iextrel(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, iextrel), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_nextrel(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nextrel), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_iinit_iterm(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, iinit_iterm), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_ninit_nterm(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, ninit_nterm), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_objc_module_info_size(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, objc_module_info_size), nValue, isBigEndian());
}

void XMACH::_set_dylib_module_64_objc_module_info_addr(qint64 nOffset, quint32 nValue)
{
    write_uint64(nOffset + offsetof(XMACH_DEF::dylib_module_64, objc_module_info_addr), nValue, isBigEndian());
}

qint64 XMACH::get_dylib_module_64_size()
{
    return sizeof(XMACH_DEF::dylib_module_64);
}

void XMACH::_set_dylib_table_of_contents_symbol_index(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_table_of_contents, symbol_index), nValue, isBigEndian());
}

void XMACH::_set_dylib_table_of_contents_module_index(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::dylib_table_of_contents, module_index), nValue, isBigEndian());
}

qint64 XMACH::get_dylib_table_of_contents_size()
{
    return sizeof(XMACH_DEF::dylib_table_of_contents);
}

void XMACH::_set_relocation_info_r_address(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::relocation_info, r_address), nValue, isBigEndian());
}

void XMACH::_set_relocation_info_value(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::relocation_info, s), nValue, isBigEndian());
}

qint64 XMACH::get_relocation_info_size()
{
    return sizeof(XMACH_DEF::relocation_info);
}

void XMACH::_set_value32_value(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset, nValue, isBigEndian());
}

qint64 XMACH::get_value32_size()
{
    return sizeof(quint32);
}

qint64 XMACH::get_dylib_reference_size()
{
    return sizeof(XMACH_DEF::dylib_reference);
}

void XMACH::_set_SC_SuperBlob_magic(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::__SC_SuperBlob, magic), nValue, true);
}

void XMACH::_set_SC_SuperBlob_length(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::__SC_SuperBlob, length), nValue, true);
}

void XMACH::_set_SC_SuperBlob_count(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::__SC_SuperBlob, count), nValue, true);
}

qint64 XMACH::get_SC_SuperBlob_size()
{
    return sizeof(XMACH_DEF::__SC_SuperBlob);
}

void XMACH::_set_BlobIndex_type(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::CS_BlobIndex, type), nValue, true);
}

void XMACH::_set_BlobIndex_offset(qint64 nOffset, quint32 nValue)
{
    write_uint32(nOffset + offsetof(XMACH_DEF::CS_BlobIndex, offset), nValue, true);
}

qint64 XMACH::get_BlobIndex_size()
{
    return sizeof(XMACH_DEF::CS_BlobIndex);
}

XMACH_DEF::dylinker_command XMACH::_read_dylinker_command(qint64 nOffset)
{
    XMACH_DEF::dylinker_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::dylinker_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::dylinker_command, cmdsize), bIsBigEndian);
    result.name = read_uint32(nOffset + offsetof(XMACH_DEF::dylinker_command, name), bIsBigEndian);

    return result;
}

XMACH_DEF::rpath_command XMACH::_read_rpath_command(qint64 nOffset)
{
    XMACH_DEF::rpath_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::rpath_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::rpath_command, cmdsize), bIsBigEndian);
    result.path = read_uint32(nOffset + offsetof(XMACH_DEF::rpath_command, path), bIsBigEndian);

    return result;
}

XMACH_DEF::source_version_command XMACH::_read_source_version_command(qint64 nOffset)
{
    XMACH_DEF::source_version_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::source_version_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::source_version_command, cmdsize), bIsBigEndian);
    result.version = read_uint64(nOffset + offsetof(XMACH_DEF::source_version_command, version), bIsBigEndian);

    return result;
}

XMACH_DEF::encryption_info_command XMACH::_read_encryption_info_command(qint64 nOffset)
{
    XMACH_DEF::encryption_info_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command, cmdsize), bIsBigEndian);
    result.cryptoff = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command, cryptoff), bIsBigEndian);
    result.cryptsize = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command, cryptsize), bIsBigEndian);
    result.cryptid = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command, cryptid), bIsBigEndian);

    return result;
}

XMACH_DEF::encryption_info_command_64 XMACH::_read_encryption_info_command_64(qint64 nOffset)
{
    XMACH_DEF::encryption_info_command_64 result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cmdsize), bIsBigEndian);
    result.cryptoff = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cryptoff), bIsBigEndian);
    result.cryptsize = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cryptsize), bIsBigEndian);
    result.cryptid = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, cryptid), bIsBigEndian);
    result.pad = read_uint32(nOffset + offsetof(XMACH_DEF::encryption_info_command_64, pad), bIsBigEndian);

    return result;
}

XMACH_DEF::entry_point_command XMACH::_read_entry_point_command(qint64 nOffset)
{
    XMACH_DEF::entry_point_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::entry_point_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::entry_point_command, cmdsize), bIsBigEndian);
    result.entryoff = read_uint64(nOffset + offsetof(XMACH_DEF::entry_point_command, entryoff), bIsBigEndian);
    result.stacksize = read_uint64(nOffset + offsetof(XMACH_DEF::entry_point_command, stacksize), bIsBigEndian);

    return result;
}

XMACH_DEF::x86_thread_state32_t XMACH::_read_x86_thread_state32_t(qint64 nOffset)
{
    XMACH_DEF::x86_thread_state32_t result = {};

    bool bIsBigEndian = isBigEndian();

    result.eax = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eax), bIsBigEndian);
    result.ebx = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ebx), bIsBigEndian);
    result.ecx = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ecx), bIsBigEndian);
    result.edx = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, edx), bIsBigEndian);
    result.edi = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, edi), bIsBigEndian);
    result.esi = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, esi), bIsBigEndian);
    result.ebp = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ebp), bIsBigEndian);
    result.esp = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, esp), bIsBigEndian);
    result.ss = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ss), bIsBigEndian);
    result.eflags = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eflags), bIsBigEndian);
    result.eip = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, eip), bIsBigEndian);
    result.cs = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, cs), bIsBigEndian);
    result.ds = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, ds), bIsBigEndian);
    result.es = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, es), bIsBigEndian);
    result.fs = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, fs), bIsBigEndian);
    result.gs = read_uint32(nOffset + offsetof(XMACH_DEF::x86_thread_state32_t, gs), bIsBigEndian);

    return result;
}

XMACH_DEF::x86_thread_state64_t XMACH::_read_x86_thread_state64_t(qint64 nOffset)
{
    XMACH_DEF::x86_thread_state64_t result = {};

    bool bIsBigEndian = isBigEndian();

    result.rax = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rax), bIsBigEndian);
    result.rbx = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rbx), bIsBigEndian);
    result.rcx = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rcx), bIsBigEndian);
    result.rdx = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rdx), bIsBigEndian);
    result.rdi = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rdi), bIsBigEndian);
    result.rsi = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rsi), bIsBigEndian);
    result.rbp = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rbp), bIsBigEndian);
    result.rsp = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rsp), bIsBigEndian);
    result.r8 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r8), bIsBigEndian);
    result.r9 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r9), bIsBigEndian);
    result.r10 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r10), bIsBigEndian);
    result.r11 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r11), bIsBigEndian);
    result.r12 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r12), bIsBigEndian);
    result.r13 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r13), bIsBigEndian);
    result.r14 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r14), bIsBigEndian);
    result.r15 = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, r15), bIsBigEndian);
    result.rip = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rip), bIsBigEndian);
    result.rflags = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, rflags), bIsBigEndian);
    result.cs = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, cs), bIsBigEndian);
    result.fs = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, fs), bIsBigEndian);
    result.gs = read_uint64(nOffset + offsetof(XMACH_DEF::x86_thread_state64_t, gs), bIsBigEndian);

    return result;
}

XMACH_DEF::ppc_thread_state32_t XMACH::_read_ppc_thread_state32_t(qint64 nOffset)
{
    XMACH_DEF::ppc_thread_state32_t result = {};

    bool bIsBigEndian = isBigEndian();

    result.srr0 = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, srr0), bIsBigEndian);
    result.srr1 = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, srr1), bIsBigEndian);

    for (qint32 i = 0; i < 32; i++) {
        result.r[i] = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, r) + sizeof(quint32) * i, bIsBigEndian);
    }

    result.ct = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, ct), bIsBigEndian);
    result.xer = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, xer), bIsBigEndian);
    result.lr = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, lr), bIsBigEndian);
    result.ctr = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, ctr), bIsBigEndian);
    result.mq = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, mq), bIsBigEndian);
    result.vrsave = read_uint32(nOffset + offsetof(XMACH_DEF::ppc_thread_state32_t, vrsave), bIsBigEndian);

    return result;
}

XMACH_DEF::arm_thread_state32_t XMACH::_read_arm_thread_state32_t(qint64 nOffset)
{
    XMACH_DEF::arm_thread_state32_t result = {};

    bool bIsBigEndian = isBigEndian();

    for (qint32 i = 0; i < 13; i++) {
        result.r[i] = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, r) + sizeof(quint32) * i, bIsBigEndian);
    }
    result.sp = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, sp), bIsBigEndian);
    result.lr = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, lr), bIsBigEndian);
    result.pc = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, pc), bIsBigEndian);
    result.cpsr = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state32_t, cpsr), bIsBigEndian);

    return result;
}

XMACH_DEF::arm_thread_state64_t XMACH::_read_arm_thread_state64_t(qint64 nOffset)
{
    XMACH_DEF::arm_thread_state64_t result = {};

    bool bIsBigEndian = isBigEndian();

    for (qint32 i = 0; i < 29; i++) {
        result.x[i] = read_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, x) + sizeof(quint64) * i, bIsBigEndian);
    }
    result.sp = read_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, sp), bIsBigEndian);
    result.lr = read_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, lr), bIsBigEndian);
    result.sp = read_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, sp), bIsBigEndian);
    result.pc = read_uint64(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, pc), bIsBigEndian);
    result.cpsr = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, cpsr), bIsBigEndian);
    result.pad = read_uint32(nOffset + offsetof(XMACH_DEF::arm_thread_state64_t, pad), bIsBigEndian);

    return result;
}

XMACH_DEF::m68k_thread_state32_t XMACH::_read_m68k_thread_state32_t(qint64 nOffset)
{
    XMACH_DEF::m68k_thread_state32_t result = {};

    bool bIsBigEndian = isBigEndian();

    for (qint32 i = 0; i < 8; i++) {
        result.dreg[i] = read_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, dreg) + sizeof(quint32) * i, bIsBigEndian);
    }

    for (qint32 i = 0; i < 8; i++) {
        result.areg[i] = read_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, areg) + sizeof(quint32) * i, bIsBigEndian);
    }

    result.pad0 = read_uint16(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, pad0), bIsBigEndian);
    result.sr = read_uint16(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, sr), bIsBigEndian);
    result.pc = read_uint32(nOffset + offsetof(XMACH_DEF::m68k_thread_state32_t, pc), bIsBigEndian);

    return result;
}

XMACH_DEF::state_hdr_t XMACH::_read_state_hdr_t(qint64 nOffset)
{
    XMACH_DEF::state_hdr_t result = {};

    bool bIsBigEndian = isBigEndian();

    result.flavor = read_uint32(nOffset + offsetof(XMACH_DEF::state_hdr_t, flavor), bIsBigEndian);
    result.count = read_uint32(nOffset + offsetof(XMACH_DEF::state_hdr_t, count), bIsBigEndian);

    return result;
}

XMACH_DEF::linkedit_data_command XMACH::_read_linkedit_data_command(qint64 nOffset)
{
    XMACH_DEF::linkedit_data_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::linkedit_data_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::linkedit_data_command, cmdsize), bIsBigEndian);
    result.dataoff = read_uint32(nOffset + offsetof(XMACH_DEF::linkedit_data_command, dataoff), bIsBigEndian);
    result.datasize = read_uint32(nOffset + offsetof(XMACH_DEF::linkedit_data_command, datasize), bIsBigEndian);

    return result;
}

XMACH_DEF::unix_thread_command XMACH::_read_unix_thread_command(qint64 nOffset)
{
    XMACH_DEF::unix_thread_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::unix_thread_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::unix_thread_command, cmdsize), bIsBigEndian);
    result.flavor = read_uint32(nOffset + offsetof(XMACH_DEF::unix_thread_command, flavor), bIsBigEndian);
    result.count = read_uint32(nOffset + offsetof(XMACH_DEF::unix_thread_command, count), bIsBigEndian);

    return result;
}

XMACH_DEF::nlist XMACH::_read_nlist(qint64 nOffset)
{
    XMACH_DEF::nlist result = {};

    bool bIsBigEndian = isBigEndian();

    result.n_strx = read_uint32(nOffset + offsetof(XMACH_DEF::nlist, n_strx), bIsBigEndian);
    result.n_type = read_uint8(nOffset + offsetof(XMACH_DEF::nlist, n_type));
    result.n_sect = read_uint8(nOffset + offsetof(XMACH_DEF::nlist, n_sect));
    result.n_desc = read_uint16(nOffset + offsetof(XMACH_DEF::nlist, n_desc), bIsBigEndian);
    result.n_value = read_uint32(nOffset + offsetof(XMACH_DEF::nlist, n_value), bIsBigEndian);

    return result;
}

XMACH_DEF::nlist_64 XMACH::_read_nlist_64(qint64 nOffset)
{
    XMACH_DEF::nlist_64 result = {};

    bool bIsBigEndian = isBigEndian();

    result.n_strx = read_uint32(nOffset + offsetof(XMACH_DEF::nlist_64, n_strx), bIsBigEndian);
    result.n_type = read_uint8(nOffset + offsetof(XMACH_DEF::nlist_64, n_type));
    result.n_sect = read_uint8(nOffset + offsetof(XMACH_DEF::nlist_64, n_sect));
    result.n_desc = read_uint16(nOffset + offsetof(XMACH_DEF::nlist_64, n_desc), bIsBigEndian);
    result.n_value = read_uint64(nOffset + offsetof(XMACH_DEF::nlist_64, n_value), bIsBigEndian);

    return result;
}

XMACH_DEF::data_in_code_entry XMACH::_read_data_in_code_entry(qint64 nOffset)
{
    XMACH_DEF::data_in_code_entry result = {};

    bool bIsBigEndian = isBigEndian();

    result.offset = read_uint32(nOffset + offsetof(XMACH_DEF::data_in_code_entry, offset), bIsBigEndian);
    result.length = read_uint16(nOffset + offsetof(XMACH_DEF::data_in_code_entry, length), bIsBigEndian);
    result.kind = read_uint16(nOffset + offsetof(XMACH_DEF::data_in_code_entry, kind), bIsBigEndian);

    return result;
}

struct dylib_module_64 {
    quint32 module_name;
    quint32 iextdefsym;
    quint32 nextdefsym;
    quint32 irefsym;
    quint32 nrefsym;
    quint32 ilocalsym;
    quint32 nlocalsym;
    quint32 iextrel;
    quint32 nextrel;
    quint32 iinit_iterm;
    quint32 ninit_nterm;
    quint32 objc_module_info_size;
    quint64 objc_module_info_addr;
};

XMACH_DEF::dylib_module XMACH::_read_dylib_module(qint64 nOffset)
{
    XMACH_DEF::dylib_module result = {};

    bool bIsBigEndian = isBigEndian();

    result.module_name = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, module_name), bIsBigEndian);
    result.iextdefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, iextdefsym), bIsBigEndian);
    result.nextdefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nextdefsym), bIsBigEndian);
    result.irefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, irefsym), bIsBigEndian);
    result.nrefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nrefsym), bIsBigEndian);
    result.ilocalsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, ilocalsym), bIsBigEndian);
    result.nlocalsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nlocalsym), bIsBigEndian);
    result.iextrel = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, iextrel), bIsBigEndian);
    result.nextrel = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, nextrel), bIsBigEndian);
    result.iinit_iterm = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, iinit_iterm), bIsBigEndian);
    result.ninit_nterm = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, ninit_nterm), bIsBigEndian);
    result.objc_module_info_addr = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, objc_module_info_addr), bIsBigEndian);
    result.objc_module_info_size = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module, objc_module_info_size), bIsBigEndian);

    return result;
}

XMACH_DEF::dylib_module_64 XMACH::_read_dylib_module_64(qint64 nOffset)
{
    XMACH_DEF::dylib_module_64 result = {};

    bool bIsBigEndian = isBigEndian();

    result.module_name = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, module_name), bIsBigEndian);
    result.iextdefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, iextdefsym), bIsBigEndian);
    result.nextdefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nextdefsym), bIsBigEndian);
    result.irefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, irefsym), bIsBigEndian);
    result.nrefsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nrefsym), bIsBigEndian);
    result.ilocalsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, ilocalsym), bIsBigEndian);
    result.nlocalsym = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nlocalsym), bIsBigEndian);
    result.iextrel = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, iextrel), bIsBigEndian);
    result.nextrel = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, nextrel), bIsBigEndian);
    result.iinit_iterm = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, iinit_iterm), bIsBigEndian);
    result.ninit_nterm = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, ninit_nterm), bIsBigEndian);
    result.objc_module_info_size = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_module_64, objc_module_info_size), bIsBigEndian);
    result.objc_module_info_addr = read_uint64(nOffset + offsetof(XMACH_DEF::dylib_module_64, objc_module_info_addr), bIsBigEndian);

    return result;
}

XMACH_DEF::dylib_table_of_contents XMACH::_read_dylib_table_of_contents(qint64 nOffset)
{
    return _read_dylib_table_of_contents(nOffset, isBigEndian());
}

XMACH_DEF::dylib_table_of_contents XMACH::_read_dylib_table_of_contents(qint64 nOffset, bool bIsBigEndian)
{
    XMACH_DEF::dylib_table_of_contents result = {};

    result.symbol_index = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_table_of_contents, symbol_index), bIsBigEndian);
    result.module_index = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_table_of_contents, module_index), bIsBigEndian);

    return result;
}

XMACH_DEF::relocation_info XMACH::_read_relocation_info(qint64 nOffset)
{
    XMACH_DEF::relocation_info result = {};

    bool bIsBigEndian = isBigEndian();

    result.r_address = read_uint32(nOffset + offsetof(XMACH_DEF::relocation_info, r_address), bIsBigEndian);
    result.s.value = read_uint32(nOffset + offsetof(XMACH_DEF::relocation_info, s), bIsBigEndian);

    return result;
}

XMACH_DEF::dylib_reference XMACH::_read_dylib_reference(qint64 nOffset)
{
    XMACH_DEF::dylib_reference result = {};

    bool bIsBigEndian = isBigEndian();

    result.s.value = read_uint32(nOffset + offsetof(XMACH_DEF::dylib_reference, s), bIsBigEndian);

    return result;
}

XMACH_DEF::__SC_SuperBlob XMACH::_read_SC_SuperBlob(qint64 nOffset)
{
    XMACH_DEF::__SC_SuperBlob result = {};

    bool bIsBigEndian = true;

    result.magic = read_uint32(nOffset + offsetof(XMACH_DEF::__SC_SuperBlob, magic), bIsBigEndian);
    result.length = read_uint32(nOffset + offsetof(XMACH_DEF::__SC_SuperBlob, length), bIsBigEndian);
    result.count = read_uint32(nOffset + offsetof(XMACH_DEF::__SC_SuperBlob, count), bIsBigEndian);

    return result;
}

XMACH_DEF::CS_BlobIndex XMACH::_read_CS_BlobIndex(qint64 nOffset)
{
    XMACH_DEF::CS_BlobIndex result = {};

    bool bIsBigEndian = true;

    result.type = read_uint32(nOffset + offsetof(XMACH_DEF::CS_BlobIndex, type), bIsBigEndian);
    result.offset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_BlobIndex, offset), bIsBigEndian);

    return result;
}

XMACH_DEF::CS_CodeDirectory XMACH::_read_CS_CodeDirectory(qint64 nOffset)
{
    XMACH_DEF::CS_CodeDirectory result = {};

    bool bIsBigEndian = true;

    result.magic = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, magic), bIsBigEndian);
    result.length = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, length), bIsBigEndian);
    result.version = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, version), bIsBigEndian);
    result.flags = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, flags), bIsBigEndian);
    result.hashOffset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, hashOffset), bIsBigEndian);
    result.identOffset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, identOffset), bIsBigEndian);
    result.nSpecialSlots = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, nSpecialSlots), bIsBigEndian);
    result.nCodeSlots = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, nCodeSlots), bIsBigEndian);
    result.codeLimit = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, codeLimit), bIsBigEndian);
    result.hashSize = read_uint8(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, hashSize));
    result.hashType = read_uint8(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, hashType));
    result.platform = read_uint8(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, platform));
    result.pageSize = read_uint8(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, pageSize));
    result.spare2 = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, spare2), bIsBigEndian);
    result.scatterOffset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, scatterOffset), bIsBigEndian);
    result.teamOffset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, teamOffset), bIsBigEndian);
    result.spare3 = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, spare3), bIsBigEndian);
    result.codeLimit64 = read_uint64(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, codeLimit64), bIsBigEndian);
    result.execSegBase = read_uint64(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, execSegBase), bIsBigEndian);
    result.execSegLimit = read_uint64(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, execSegLimit), bIsBigEndian);
    result.execSegFlags = read_uint64(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, execSegFlags), bIsBigEndian);
    result.runtime = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, runtime), bIsBigEndian);
    result.preEncryptOffset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, preEncryptOffset), bIsBigEndian);
    result.linkageHashType = read_uint8(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, linkageHashType));
    result.linkageTruncated = read_uint8(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, linkageTruncated));
    result.spare4 = read_uint16(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, spare4), bIsBigEndian);
    result.linkageOffset = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, linkageOffset), bIsBigEndian);
    result.linkageSize = read_uint32(nOffset + offsetof(XMACH_DEF::CS_CodeDirectory, linkageSize), bIsBigEndian);

    return result;
}

XMACH_DEF::dyld_chained_fixups_header XMACH::_read_dyld_chained_fixups_header(qint64 nOffset)
{
    XMACH_DEF::dyld_chained_fixups_header result = {};

    bool bIsBigEndian = isBigEndian();

    result.fixups_version = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, fixups_version), bIsBigEndian);
    result.starts_offset = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, starts_offset), bIsBigEndian);
    result.imports_offset = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, imports_offset), bIsBigEndian);
    result.symbols_offset = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, symbols_offset), bIsBigEndian);
    result.imports_count = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, imports_count), bIsBigEndian);
    result.imports_format = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, imports_format), bIsBigEndian);
    result.symbols_format = read_uint32(nOffset + offsetof(XMACH_DEF::dyld_chained_fixups_header, symbols_format), bIsBigEndian);

    return result;
}

XMACH_DEF::twolevel_hints_command XMACH::_read_twolevel_hints_command(qint64 nOffset)
{
    XMACH_DEF::twolevel_hints_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::twolevel_hints_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::twolevel_hints_command, cmdsize), bIsBigEndian);
    result.offset = read_uint32(nOffset + offsetof(XMACH_DEF::twolevel_hints_command, offset), bIsBigEndian);
    result.nhints = read_uint32(nOffset + offsetof(XMACH_DEF::twolevel_hints_command, nhints), bIsBigEndian);

    return result;
}

XMACH_DEF::build_tool_version XMACH::_read_build_tool_version(qint64 nOffset)
{
    return _read_build_tool_version(nOffset, isBigEndian());
}

XMACH_DEF::build_tool_version XMACH::_read_build_tool_version(qint64 nOffset, bool bIsBigEndian)
{
    XMACH_DEF::build_tool_version result = {};

    result.tool = read_uint32(nOffset + offsetof(XMACH_DEF::build_tool_version, tool), bIsBigEndian);
    result.version = read_uint32(nOffset + offsetof(XMACH_DEF::build_tool_version, version), bIsBigEndian);

    return result;
}

QList<XMACH::NLIST_RECORD> XMACH::getNlistRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(XMACH_DEF::S_LC_SYMTAB);

    return getNlistRecords(&listCommandRecords);
}

QList<XMACH::NLIST_RECORD> XMACH::getNlistRecords(QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    QList<NLIST_RECORD> listResult;

    bool bIs64 = is64();

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_SYMTAB, 0, pListCommandRecords);

    if (nOffset != -1) {
        XMACH_DEF::symtab_command symtab = _read_symtab_command(nOffset);

        nOffset = symtab.symoff;

        for (qint32 i = 0; i < (int)(symtab.nsyms); i++) {
            NLIST_RECORD record = {};

            record.nStructOffset = nOffset;
            record.bIs64 = bIs64;

            if (bIs64) {
                record.s.nlist64 = _read_nlist_64(nOffset);

                nOffset += get_nlist_64_size();

                if (record.s.nlist64.n_strx == 0) {
                    break;
                }
            } else {
                record.s.nlist32 = _read_nlist(nOffset);

                nOffset += get_nlist_size();

                if (record.s.nlist32.n_strx == 0) {
                    break;
                }
            }

            listResult.append(record);
        }
    }

    return listResult;
}

XMACH::NLIST_RECORD XMACH::searchNlistRecordByValue(QList<XMACH::NLIST_RECORD> *pList, quint64 nValue, bool bValidName)
{
    XMACH::NLIST_RECORD result = {};

    qint32 nNumberOfRecords = pList->count();

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        bool bSuccess = false;

        if (pList->at(i).bIs64) {
            if (pList->at(i).s.nlist64.n_value == nValue) {
                bSuccess = true;
            }
        } else {
            if (pList->at(i).s.nlist32.n_value == (quint32)nValue) {
                bSuccess = true;
            }
        }

        if (bSuccess) {
            if (bValidName) {
                bSuccess = false;

                if (pList->at(i).bIs64) {
                    if (pList->at(i).s.nlist64.n_strx > 1) {
                        bSuccess = true;
                    }
                } else {
                    if (pList->at(i).s.nlist32.n_strx > 1) {
                        bSuccess = true;
                    }
                }
            }
        }

        if (bSuccess) {
            result = pList->at(i);
            break;
        }
    }

    return result;
}

QList<XMACH::TOC_RECORD> XMACH::get_toc_list()
{
    QList<TOC_RECORD> listResult;

    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();
    bool bIsBigEndian = isBigEndian();

    qint64 nOffset = dysymtab.tocoff;
    qint32 nNumberOfRecords = _getFittingRecordCount(this, nOffset, dysymtab.ntoc, get_dylib_table_of_contents_size());

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        TOC_RECORD record = {};

        record.nStructOffset = nOffset;

        record.toc = _read_dylib_table_of_contents(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += get_dylib_table_of_contents_size();
    }

    return listResult;
}

QList<XMACH::MODTAB_RECORD> XMACH::get_modtab_list()
{
    QList<MODTAB_RECORD> listResult;

    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();

    bool bIs64 = is64();

    qint64 nOffset = dysymtab.modtaboff;
    qint32 nNumberOfRecords = _getFittingRecordCount(this, nOffset, dysymtab.nmodtab, bIs64 ? get_dylib_module_64_size() : get_dylib_module_size());

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        MODTAB_RECORD record = {};

        record.nStructOffset = nOffset;
        record.bIs64 = bIs64;

        if (bIs64) {
            record.s.module64 = _read_dylib_module_64(nOffset);
        } else {
            record.s.module32 = _read_dylib_module(nOffset);
        }

        listResult.append(record);

        if (bIs64) {
            nOffset += get_dylib_module_64_size();
        } else {
            nOffset += get_dylib_module_size();
        }
    }

    return listResult;
}

QList<XMACH::REFERENCE_RECORD> XMACH::get_extrefsyms_list()
{
    QList<REFERENCE_RECORD> listResult;

    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();
    bool bIsBigEndian = isBigEndian();

    qint64 nOffset = dysymtab.extrefsymoff;
    qint32 nNumberOfRecords = _getFittingRecordCount(this, nOffset, dysymtab.nextrefsyms, get_dylib_reference_size());

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        REFERENCE_RECORD record = {};
        record.nStructOffset = nOffset;
        record.reference.s.value = read_uint32(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += get_dylib_reference_size();
    }

    return listResult;
}

QList<XMACH::VALUE32_RECORD> XMACH::get_indirectsyms_list()
{
    QList<VALUE32_RECORD> listResult;

    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();

    listResult = getValue32Records(dysymtab.indirectsymoff, dysymtab.nindirectsyms);

    return listResult;
}

QList<XMACH::RELOC_RECORD> XMACH::get_extrel_list()
{
    QList<RELOC_RECORD> listResult;

    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();

    listResult = getRelocRecords(dysymtab.extreloff, dysymtab.nextrel);

    return listResult;
}

QList<XMACH::RELOC_RECORD> XMACH::get_locrel_list()
{
    QList<RELOC_RECORD> listResult;

    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();

    listResult = getRelocRecords(dysymtab.locreloff, dysymtab.nlocrel);

    return listResult;
}

QList<XMACH::RELOC_RECORD> XMACH::getRelocRecords(qint64 nOffset, qint32 nNumberOfRecords)
{
    QList<XMACH::RELOC_RECORD> listResult;

    nNumberOfRecords = _getFittingRecordCount(this, nOffset, (quint32)qMax(nNumberOfRecords, 0), get_relocation_info_size());

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        RELOC_RECORD record = {};

        record.nStructOffset = nOffset;

        record.reloc = _read_relocation_info(nOffset);

        listResult.append(record);

        nOffset += get_relocation_info_size();
    }

    return listResult;
}

QList<XMACH::VALUE32_RECORD> XMACH::getValue32Records(qint64 nOffset, qint32 nNumberOfRecords)
{
    QList<VALUE32_RECORD> listResult;
    bool bIsBigEndian = isBigEndian();

    nNumberOfRecords = _getFittingRecordCount(this, nOffset, (quint32)qMax(nNumberOfRecords, 0), get_value32_size());

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        VALUE32_RECORD record = {};
        record.nStructOffset = nOffset;
        record.nValue = read_uint32(nOffset, bIsBigEndian);

        listResult.append(record);

        nOffset += get_value32_size();
    }

    return listResult;
}

XBinary::OFFSETSIZE XMACH::getStringTableOffsetSize()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords(XMACH_DEF::S_LC_SYMTAB);

    return getStringTableOffsetSize(&listCommandRecords);
}

XBinary::OFFSETSIZE XMACH::getStringTableOffsetSize(QList<XMACH::COMMAND_RECORD> *pListCommandRecords)
{
    OFFSETSIZE osResult = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_SYMTAB, 0, pListCommandRecords);

    if (nOffset != -1) {
        XMACH_DEF::symtab_command symtab = _read_symtab_command(nOffset);

        osResult.nOffset = symtab.stroff;
        osResult.nSize = symtab.strsize;
    }

    return osResult;
}

XMACH_DEF::dyld_info_command XMACH::get_dyld_info()
{
    XMACH_DEF::dyld_info_command result = {};

    QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords();

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_DYLD_INFO_ONLY, 0, &listCommandRecords);

    if (nOffset == -1) {
        nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_DYLD_INFO, 0, &listCommandRecords);
    }

    if (nOffset != -1) {
        result = _read_dyld_info_command(nOffset);
    }

    return result;
}

XMACH_DEF::symtab_command XMACH::get_symtab()
{
    XMACH_DEF::symtab_command result = {};

    QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords(XMACH_DEF::S_LC_SYMTAB);

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_SYMTAB, 0, &listCommandRecords);

    if (nOffset != -1) {
        result = _read_symtab_command(nOffset);
    }

    return result;
}

XMACH_DEF::dysymtab_command XMACH::get_dysymtab()
{
    XMACH_DEF::dysymtab_command result = {};

    QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords(XMACH_DEF::S_LC_DYSYMTAB);

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_DYSYMTAB, 0, &listCommandRecords);

    if (nOffset != -1) {
        result = _read_dysymtab_command(nOffset);
    }

    return result;
}

XMACH_DEF::encryption_info_command XMACH::get_encryption_info()
{
    XMACH_DEF::encryption_info_command result = {};

    QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords(XMACH_DEF::S_LC_ENCRYPTION_INFO);

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_ENCRYPTION_INFO, 0, &listCommandRecords);

    if (nOffset != -1) {
        result = _read_encryption_info_command(nOffset);
    }

    return result;
}

XMACH_DEF::encryption_info_command_64 XMACH::get_encryption_info_64()
{
    XMACH_DEF::encryption_info_command_64 result = {};

    QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords(XMACH_DEF::S_LC_ENCRYPTION_INFO_64);

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_ENCRYPTION_INFO_64, 0, &listCommandRecords);

    if (nOffset != -1) {
        result = _read_encryption_info_command_64(nOffset);
    }

    return result;
}

XMACH_DEF::linkedit_data_command XMACH::get_linkedit_data(quint32 nCommandID)
{
    XMACH_DEF::linkedit_data_command result = {};

    QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords(nCommandID);

    qint64 nOffset = getCommandRecordOffset(nCommandID, 0, &listCommandRecords);

    if (nOffset != -1) {
        result = _read_linkedit_data_command(nOffset);
    }

    return result;
}

QList<XMACH::FUNCTION_RECORD> XMACH::getFunctionRecords(qint64 nOffset, qint64 nSize)
{
    return getFunctionRecords(nOffset, nSize, nullptr);
}

QList<XMACH::DICE_RECORD> XMACH::getDiceRecords(qint64 nOffset, qint64 nSize)
{
    QList<XMACH::DICE_RECORD> listRecords;

    // Only whole entries that lie in the file; the count is capped like the other tables.
    qint64 nEntrySize = sizeof(XMACH_DEF::data_in_code_entry);
    qint64 nNumberOfEntries = _getFittingRecordCount(this, nOffset, (quint32)qMin(qMax(nSize, (qint64)0) / nEntrySize, (qint64)0xFFFFFFFF), nEntrySize);
    nSize = nNumberOfEntries * nEntrySize;

    for (qint64 nCurrentOffset = nOffset; nCurrentOffset < (nOffset + nSize);) {
        XMACH::DICE_RECORD record = {};
        record.nStructOffset = nCurrentOffset;
        record.dice = _read_data_in_code_entry(nCurrentOffset);

        listRecords.append(record);

        nCurrentOffset += sizeof(XMACH_DEF::data_in_code_entry);
    }

    return listRecords;
}

QString XMACH::getIndexSymbolName(quint32 nValue)
{
    QList<XMACH::NLIST_RECORD> listNlist = getNlistRecords();
    XBinary::OFFSETSIZE osStringTable = getStringTableOffsetSize();

    return getIndexSymbolName(nValue, &listNlist, osStringTable.nOffset, osStringTable.nSize);
}

QString XMACH::getIndexSymbolName(quint32 nValue, QList<XMACH::NLIST_RECORD> *pNlistList, qint64 nStringTableOffset, qint64 nStringTableSize)
{
    QString sResult;

    if (nValue == XMACH_DEF::S_INDIRECT_SYMBOL_ABS) {
        sResult = "INDIRECT_SYMBOL_ABS";
    } else if (nValue == XMACH_DEF::S_INDIRECT_SYMBOL_LOCAL) {
        sResult = "INDIRECT_SYMBOL_LOCAL";
    } else if (nValue < (quint32)pNlistList->count()) {
        XMACH::NLIST_RECORD nlist_record = pNlistList->at(nValue);

        if (nlist_record.bIs64) {
            sResult = getStringFromIndex(nStringTableOffset, nStringTableSize, nlist_record.s.nlist64.n_strx);
        } else {
            sResult = getStringFromIndex(nStringTableOffset, nStringTableSize, nlist_record.s.nlist32.n_strx);
        }
    }

    return sResult;
}

XBinary::MODE XMACH::getMode()
{
    MODE result = MODE_32;

    quint32 nMagic = getHeader_magic();

    if ((nMagic == XMACH_DEF::S_MH_MAGIC_64) || (nMagic == XMACH_DEF::S_MH_CIGAM_64)) {
        result = MODE_64;
    } else {
        result = MODE_32;
    }

    return result;
}

QString XMACH::getArch()
{
    quint32 nCpuType = getHeader_cputype();
    quint32 nCpuSubType = getHeader_cpusubtype();

    return _getArch(nCpuType, nCpuSubType);
}

QString XMACH::_getArch(quint32 nCpuType, quint32 nCpuSubType)
{
    QString sResult = getHeaderCpuTypesS().value(nCpuType, tr("Unknown"));

    if (nCpuType == XMACH_DEF::S_CPU_TYPE_MC680x0) {
        QMap<quint64, QString> mapCpuSubTypesS = getHeaderCpuSubTypesS(nCpuType);

        if (mapCpuSubTypesS.contains(nCpuSubType)) {
            sResult = mapCpuSubTypesS.value(nCpuSubType, tr("Unknown"));
        }
    } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_ARM) || (nCpuType == XMACH_DEF::S_CPU_TYPE_ARM64)) {
        QMap<quint64, QString> mapCpuSubTypesS = getHeaderCpuSubTypesS(nCpuType);

        if (nCpuSubType && (mapCpuSubTypesS.contains(nCpuSubType))) {
            sResult = mapCpuSubTypesS.value(nCpuSubType, tr("Unknown"));
        }
    }

    return sResult;
}

XBinary::FT XMACH::getFileType()
{
    FT result = FT_MACHO32;

    MODE mode = getMode();

    if (mode == MODE_32) {
        result = FT_MACHO32;
    } else if (mode == MODE_64) {
        result = FT_MACHO64;
    }

    return result;
}

qint32 XMACH::getType()
{
    qint32 nResult = TYPE_UNKNOWN;

    quint32 nFileType = getHeader_filetype();

    if (nFileType == XMACH_DEF::S_MH_OBJECT) nResult = TYPE_OBJECT;
    else if (nFileType == XMACH_DEF::S_MH_EXECUTE) nResult = TYPE_EXECUTE;
    else if (nFileType == XMACH_DEF::S_MH_FVMLIB) nResult = TYPE_FVMLIB;
    else if (nFileType == XMACH_DEF::S_MH_CORE) nResult = TYPE_CORE;
    else if (nFileType == XMACH_DEF::S_MH_PRELOAD) nResult = TYPE_PRELOAD;
    else if (nFileType == XMACH_DEF::S_MH_DYLIB) nResult = TYPE_DYLIB;
    else if (nFileType == XMACH_DEF::S_MH_DYLINKER) nResult = TYPE_DYLINKER;
    else if (nFileType == XMACH_DEF::S_MH_BUNDLE) nResult = TYPE_BUNDLE;
    else if (nFileType == XMACH_DEF::S_MH_DYLIB_STUB) nResult = TYPE_DYLIB_STUB;
    else if (nFileType == XMACH_DEF::S_MH_DSYM) nResult = TYPE_DSYM;
    else if (nFileType == XMACH_DEF::S_MH_KEXT_BUNDLE) nResult = TYPE_KEXT_BUNDLE;
    else if (nFileType == XMACH_DEF::S_MH_FILESET) nResult = TYPE_FILESET;
    else if (nFileType == XMACH_DEF::S_MH_GPU_EXECUTE) nResult = TYPE_GPU_EXECUTE;
    else if (nFileType == XMACH_DEF::S_MH_GPU_DYLIB) nResult = TYPE_GPU_DYLIB;

    return nResult;
}

QString XMACH::typeIdToString(qint32 nType)
{
    QString sResult = tr("Unknown");

    switch (nType) {
        case TYPE_UNKNOWN: sResult = tr("Unknown"); break;
        case TYPE_OBJECT: sResult = QString("OBJECT"); break;
        case TYPE_EXECUTE: sResult = QString("EXECUTE"); break;
        case TYPE_FVMLIB: sResult = QString("FVMLIB"); break;
        case TYPE_CORE: sResult = QString("CORE"); break;
        case TYPE_PRELOAD: sResult = QString("PRELOAD"); break;
        case TYPE_DYLIB: sResult = QString("DYLIB"); break;
        case TYPE_DYLINKER: sResult = QString("DYLINKER"); break;
        case TYPE_BUNDLE: sResult = QString("BUNDLE"); break;
        case TYPE_DYLIB_STUB: sResult = QString("DYLIB_STUB"); break;
        case TYPE_DSYM: sResult = QString("DSYM"); break;
        case TYPE_KEXT_BUNDLE: sResult = QString("KEXT_BUNDLE"); break;
        case TYPE_FILESET: sResult = QString("FILESET"); break;
        case TYPE_GPU_EXECUTE: sResult = QString("GPU_EXECUTE"); break;
        case TYPE_GPU_DYLIB: sResult = QString("GPU_DYLIB"); break;
    }

    return sResult;
}

QString XMACH::getFileFormatExt()
{
    QString sResult;

    TYPE _type = (TYPE)getType();

    if (_type == TYPE_DYLIB) {
        sResult = "dylib";
    } else if (_type == TYPE_OBJECT) {
        sResult = "o";
    } else if (_type == TYPE_BUNDLE) {
        sResult = "bundle";
    } else {
        sResult = "macho";
    }

    return sResult;
}

QString XMACH::getFileFormatExtsString()
{
    return "macho, dylib, o, bundle";
}

qint64 XMACH::getFileFormatSize(PDSTRUCT *pPdStruct)
{
    return _calculateRawSize(pPdStruct);
}

XBinary::FILEFORMATINFO XMACH::getFileFormatInfo(PDSTRUCT *pPdStruct)
{
    FILEFORMATINFO result = {};

    result.bIsValid = isValid(pPdStruct);

    if (result.bIsValid) {
        result.nSize = getSize();

        result.fileType = getFileType();
        result.sExt = getFileFormatExt();
        result.sVersion = getVersion();
        result.sInfo = getInfo();
        result.osName = getOsName();
        result.sOsVersion = getOsVersion();
        result.sArch = getArch();
        result.mode = getMode();
        result.sType = typeIdToString(getType());
        result.endian = getEndian();
        result.sMIME = getMIMEString();

        result.osName = OSNAME_MAC_OS;

        quint32 nCPUType = getHeader_cputype();
        quint32 nCpuSubType = getHeader_cpusubtype();

        if (nCPUType == XMACH_DEF::S_CPU_TYPE_MC680x0) {
            result.osName = OSNAME_MAC_OS;
            result.sOsVersion = "1.0-8.1";
        } else if (nCPUType == XMACH_DEF::S_CPU_TYPE_POWERPC) {
            result.osName = OSNAME_MAC_OS;
            result.sOsVersion = "7.1.2-9.22";
        } else if (nCPUType == XMACH_DEF::S_CPU_TYPE_POWERPC64) {
            result.osName = OSNAME_MAC_OS_X;
            result.sOsVersion = "10.4-10.6";
        } else if (nCPUType == XMACH_DEF::S_CPU_TYPE_I386) {
            result.osName = OSNAME_MAC_OS_X;
            result.sOsVersion = "10.4-10.14";
        } else if (nCPUType == XMACH_DEF::S_CPU_TYPE_X86_64) {
            result.osName = OSNAME_MAC_OS_X;
            result.sOsVersion = "10.4-10.14";
        } else if ((nCPUType == XMACH_DEF::S_CPU_TYPE_ARM) || (nCPUType == XMACH_DEF::S_CPU_TYPE_ARM64)) {
            result.osName = OSNAME_IOS;

            if (nCpuSubType == XMACH_DEF::S_CPU_SUBTYPE_ARM_V6) {
                result.osName = OSNAME_IPHONEOS;
                result.sOsVersion = "1.0-4.2.1";  // TODO Check
            } else if (nCpuSubType == XMACH_DEF::S_CPU_SUBTYPE_ARM_V7) {
                result.osName = OSNAME_IPHONEOS;
                result.sOsVersion = "3.0-10.3.4";  // TODO Check
            } else if (nCPUType == XMACH_DEF::S_CPU_TYPE_ARM64) {
                result.osName = OSNAME_IOS;
                result.sOsVersion = "7.0-16.0";  // TODO Check
            }
        }

        qint64 nVersionMinOffset = -1;
        qint64 nBuildVersionOffset = -1;

        QList<XMACH::COMMAND_RECORD> listCommandRecords = getCommandRecords();

        if (isCommandPresent(XMACH_DEF::S_LC_BUILD_VERSION, &listCommandRecords)) {
            nBuildVersionOffset = getCommandRecordOffset(XMACH_DEF::S_LC_BUILD_VERSION, 0, &listCommandRecords);
        } else if (isCommandPresent(XMACH_DEF::S_LC_VERSION_MIN_IPHONEOS, &listCommandRecords)) {
            nVersionMinOffset = getCommandRecordOffset(XMACH_DEF::S_LC_VERSION_MIN_IPHONEOS, 0, &listCommandRecords);
            result.osName = OSNAME_IOS;
        } else if (isCommandPresent(XMACH_DEF::S_LC_VERSION_MIN_MACOSX, &listCommandRecords)) {
            nVersionMinOffset = getCommandRecordOffset(XMACH_DEF::S_LC_VERSION_MIN_MACOSX, 0, &listCommandRecords);
            result.osName = OSNAME_MACOS;
        } else if (isCommandPresent(XMACH_DEF::S_LC_VERSION_MIN_TVOS, &listCommandRecords)) {
            nVersionMinOffset = getCommandRecordOffset(XMACH_DEF::S_LC_VERSION_MIN_TVOS, 0, &listCommandRecords);
            result.osName = OSNAME_TVOS;
        } else if (isCommandPresent(XMACH_DEF::S_LC_VERSION_MIN_WATCHOS, &listCommandRecords)) {
            nVersionMinOffset = getCommandRecordOffset(XMACH_DEF::S_LC_VERSION_MIN_WATCHOS, 0, &listCommandRecords);
            result.osName = OSNAME_WATCHOS;
        }

        if (nBuildVersionOffset != -1) {
            XMACH_DEF::build_version_command build_version = _read_build_version_command(nBuildVersionOffset);

            if (build_version.platform == XMACH_DEF::S_PLATFORM_MACOS) result.osName = OSNAME_MACOS;
            else if ((build_version.platform == XMACH_DEF::S_PLATFORM_IOS) || (build_version.platform == XMACH_DEF::S_PLATFORM_IOSSIMULATOR))
                result.osName = OSNAME_IOS;  // TODO iPadOS
            else if ((build_version.platform == XMACH_DEF::S_PLATFORM_TVOS) || (build_version.platform == XMACH_DEF::S_PLATFORM_TVOSSIMULATOR))
                result.osName = OSNAME_TVOS;
            else if ((build_version.platform == XMACH_DEF::S_PLATFORM_WATCHOS) || (build_version.platform == XMACH_DEF::S_PLATFORM_WATCHOSSIMULATOR))
                result.osName = OSNAME_WATCHOS;
            else if (build_version.platform == XMACH_DEF::S_PLATFORM_BRIDGEOS) result.osName = OSNAME_BRIDGEOS;
            else if (build_version.platform == XMACH_DEF::S_PLATFORM_MACCATALYST) result.osName = OSNAME_MACCATALYST;
            else if (build_version.platform == XMACH_DEF::S_PLATFORM_DRIVERKIT) result.osName = OSNAME_MACDRIVERKIT;
            else if (build_version.platform == XMACH_DEF::S_PLATFORM_FIRMWARE) result.osName = OSNAME_MACFIRMWARE;
            else if (build_version.platform == XMACH_DEF::S_PLATFORM_SEPOS) result.osName = OSNAME_SEPOS;

            if (build_version.minos) {
                result.sOsVersion = XBinary::get_uint32_full_version(build_version.minos);
            }
        } else if (nVersionMinOffset != -1) {
            XMACH_DEF::version_min_command version_min = _read_version_min_command(nVersionMinOffset);

            result.sOsVersion = XBinary::get_uint32_full_version(version_min.version);
        } else {
            QList<XMACH::LIBRARY_RECORD> listLibraryRecords = getLibraryRecords(XMACH_DEF::S_LC_LOAD_DYLIB);

            if (XMACH::isLibraryRecordNamePresent("Foundation", &listLibraryRecords)) {
                quint32 nVersion = XMACH::getLibraryCurrentVersion("Foundation", &listLibraryRecords);

                if ((result.osName == OSNAME_MAC_OS_X) || (result.osName == OSNAME_OS_X) || (result.osName == OSNAME_MACOS)) {
                    if ((nVersion >= S_FULL_VERSION(397, 40, 0)) && (nVersion < S_FULL_VERSION(425, 0, 0))) result.sOsVersion = "10.0.0";
                    else if (nVersion < S_FULL_VERSION(567, 0, 0)) result.sOsVersion = "10.3.0";
                    else if (nVersion < S_FULL_VERSION(677, 0, 0)) result.sOsVersion = "10.4.0";
                    else if (nVersion < S_FULL_VERSION(677, 24, 0)) result.sOsVersion = "10.5.0";
                    else if (nVersion < S_FULL_VERSION(751, 0, 0)) result.sOsVersion = "10.5.7";
                    else if (nVersion < S_FULL_VERSION(833, 10, 0)) result.sOsVersion = "10.6.0";
                    else if (nVersion < S_FULL_VERSION(833, 25, 0)) result.sOsVersion = "10.7.0";
                    else if (nVersion < S_FULL_VERSION(945, 18, 0)) result.sOsVersion = "10.7.4";
                    else if (nVersion < S_FULL_VERSION(1151, 16, 0)) result.sOsVersion = "10.8.4";
                    else if (nVersion < S_FULL_VERSION(1200, 0, 0)) result.sOsVersion = "10.10.0";  // TODO Check

                    if (nVersion < S_FULL_VERSION(833, 10, 0)) {
                        result.osName = OSNAME_MAC_OS_X;
                    }
                    // TODO !
                } else if ((result.osName == OSNAME_IPHONEOS) || (result.osName == OSNAME_IOS) || (result.osName == OSNAME_IPADOS)) {
                    if (nVersion < S_FULL_VERSION(678, 24, 0)) result.sOsVersion = "1.0.0";
                    else if (nVersion < S_FULL_VERSION(678, 26, 0)) result.sOsVersion = "2.0.0";
                    else if (nVersion < S_FULL_VERSION(678, 29, 0)) result.sOsVersion = "2.1.0";
                    else if (nVersion < S_FULL_VERSION(678, 47, 0)) result.sOsVersion = "2.2.0";
                    else if (nVersion < S_FULL_VERSION(678, 51, 0)) result.sOsVersion = "3.0.0";
                    else if (nVersion < S_FULL_VERSION(678, 60, 0)) result.sOsVersion = "3.1.0";
                    else if (nVersion < S_FULL_VERSION(751, 32, 0)) result.sOsVersion = "3.2.0";
                    else if (nVersion < S_FULL_VERSION(751, 37, 0)) result.sOsVersion = "4.0.0";
                    else if (nVersion < S_FULL_VERSION(751, 49, 0)) result.sOsVersion = "4.1.0";
                    else if (nVersion < S_FULL_VERSION(881, 0, 0)) result.sOsVersion = "4.2.0";
                    else if (nVersion < S_FULL_VERSION(890, 10, 0)) result.sOsVersion = "5.0.0";
                    else if (nVersion < S_FULL_VERSION(992, 0, 0)) result.sOsVersion = "5.1.0";
                    else if (nVersion < S_FULL_VERSION(993, 0, 0)) result.sOsVersion = "6.0.0";
                    else if (nVersion < S_FULL_VERSION(1047, 20, 0)) result.sOsVersion = "6.1.0";
                    else if (nVersion < S_FULL_VERSION(1047, 25, 0)) result.sOsVersion = "7.0.0";
                    else if (nVersion < S_FULL_VERSION(1140, 11, 0)) result.sOsVersion = "7.1.0";
                    else if (nVersion < S_FULL_VERSION(1141, 1, 0)) result.sOsVersion = "8.0.0";
                    else if (nVersion < S_FULL_VERSION(1142, 14, 0)) result.sOsVersion = "8.1.0";
                    else if (nVersion < S_FULL_VERSION(1144, 17, 0)) result.sOsVersion = "8.2.0";
                    else if (nVersion < S_FULL_VERSION(1200, 0, 0)) result.sOsVersion = "8.3.0";  // TODO Check

                    if (nVersion < S_FULL_VERSION(751, 32, 0)) {
                        result.osName = OSNAME_IPHONEOS;
                    } else {
                        result.osName = OSNAME_IOS;
                    }
                }
            }
        }

        if (result.nSize == 0) {
            result.bIsValid = false;
        }
    }

    return result;
}

bool XMACH::handleImport(qint64 nOffset, qint64 nRelOffset, qint64 nSize, QList<EXPORT_RECORD> *pListExportRecords, const QString &sCurrentName, PDSTRUCT *pPdStruct)
{
    // Walks the export trie at nOffset (nSize bytes) from the node at nRelOffset. Reads stay inside the
    // trie, flags/address follow each other correctly and a node is visited once (no endless recursion).
    if ((nRelOffset < 0) || (nRelOffset >= nSize) || (!pListExportRecords)) {
        return false;
    }

    QByteArray baData = _readLinkeditBlob(nOffset, nSize, XMACH_MAX_BLOB_SIZE);

    if (nRelOffset >= baData.size()) {
        return false;
    }

    QList<EXPORT_TRIE_RECORD> listRecords;

    _getExportTrieRecords(baData, nOffset, nRelOffset, sCurrentName, &listRecords, pPdStruct);

    qint32 nNumberOfRecords = listRecords.count();

    for (qint32 i = 0; i < nNumberOfRecords; i++) {
        EXPORT_RECORD exportRecord = {};
        exportRecord.sName = listRecords.at(i).sName;
        exportRecord.nOffset = (qint64)listRecords.at(i).nAddress;
        exportRecord.nFlags = (quint32)listRecords.at(i).nFlags;

        pListExportRecords->append(exportRecord);
    }

    return true;
}

QString XMACH::structIDToString(quint32 nID)
{
    return XBinary::XCONVERT_idToTransString(nID, _TABLE_XMACH_STRUCTID, sizeof(_TABLE_XMACH_STRUCTID) / sizeof(XBinary::XCONVERT));
}

QString XMACH::structIDToFtString(quint32 nID)
{
    return XBinary::XCONVERT_idToFtString(nID, _TABLE_XMACH_STRUCTID, sizeof(_TABLE_XMACH_STRUCTID) / sizeof(XBinary::XCONVERT));
}

quint32 XMACH::ftStringToStructID(const QString &sFtString)
{
    return XCONVERT_ftStringToId(sFtString, _TABLE_XMACH_STRUCTID, sizeof(_TABLE_XMACH_STRUCTID) / sizeof(XBinary::XCONVERT));
}

QList<XBinary::XFRECORD> XMACH::getXFRecords(FT fileType, quint32 nStructID, const XLOC &xLoc)
{
    Q_UNUSED(fileType)
    Q_UNUSED(xLoc)

    QList<XBinary::XFRECORD> listResult;

    if (nStructID == STRUCTID_mach_header) {
        listResult.append({"magic", (qint32)offsetof(XMACH_DEF::mach_header, magic), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cputype", (qint32)offsetof(XMACH_DEF::mach_header, cputype), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cpusubtype", (qint32)offsetof(XMACH_DEF::mach_header, cpusubtype), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"filetype", (qint32)offsetof(XMACH_DEF::mach_header, filetype), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"ncmds", (qint32)offsetof(XMACH_DEF::mach_header, ncmds), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"sizeofcmds", (qint32)offsetof(XMACH_DEF::mach_header, sizeofcmds), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"flags", (qint32)offsetof(XMACH_DEF::mach_header, flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_mach_header_64) {
        listResult.append({"magic", (qint32)offsetof(XMACH_DEF::mach_header_64, magic), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cputype", (qint32)offsetof(XMACH_DEF::mach_header_64, cputype), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cpusubtype", (qint32)offsetof(XMACH_DEF::mach_header_64, cpusubtype), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"filetype", (qint32)offsetof(XMACH_DEF::mach_header_64, filetype), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"ncmds", (qint32)offsetof(XMACH_DEF::mach_header_64, ncmds), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"sizeofcmds", (qint32)offsetof(XMACH_DEF::mach_header_64, sizeofcmds), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"flags", (qint32)offsetof(XMACH_DEF::mach_header_64, flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"reserved", (qint32)offsetof(XMACH_DEF::mach_header_64, reserved), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_load_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::load_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::load_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
    } else if (nStructID == STRUCTID_segment_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::segment_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::segment_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"segname", (qint32)offsetof(XMACH_DEF::segment_command, segname), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"vmaddr", (qint32)offsetof(XMACH_DEF::segment_command, vmaddr), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"vmsize", (qint32)offsetof(XMACH_DEF::segment_command, vmsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"fileoff", (qint32)offsetof(XMACH_DEF::segment_command, fileoff), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"filesize", (qint32)offsetof(XMACH_DEF::segment_command, filesize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"maxprot", (qint32)offsetof(XMACH_DEF::segment_command, maxprot), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"initprot", (qint32)offsetof(XMACH_DEF::segment_command, initprot), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"nsects", (qint32)offsetof(XMACH_DEF::segment_command, nsects), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"flags", (qint32)offsetof(XMACH_DEF::segment_command, flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_segment_command_64) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::segment_command_64, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::segment_command_64, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"segname", (qint32)offsetof(XMACH_DEF::segment_command_64, segname), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"vmaddr", (qint32)offsetof(XMACH_DEF::segment_command_64, vmaddr), 8, XFRECORD_FLAG_NONE, VT_UINT64});
        listResult.append({"vmsize", (qint32)offsetof(XMACH_DEF::segment_command_64, vmsize), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"fileoff", (qint32)offsetof(XMACH_DEF::segment_command_64, fileoff), 8, XFRECORD_FLAG_NONE, VT_UINT64});
        listResult.append({"filesize", (qint32)offsetof(XMACH_DEF::segment_command_64, filesize), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"maxprot", (qint32)offsetof(XMACH_DEF::segment_command_64, maxprot), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"initprot", (qint32)offsetof(XMACH_DEF::segment_command_64, initprot), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"nsects", (qint32)offsetof(XMACH_DEF::segment_command_64, nsects), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"flags", (qint32)offsetof(XMACH_DEF::segment_command_64, flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_section) {
        listResult.append({"sectname", (qint32)offsetof(XMACH_DEF::section, sectname), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"segname", (qint32)offsetof(XMACH_DEF::section, segname), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"addr", (qint32)offsetof(XMACH_DEF::section, addr), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
        listResult.append({"size", (qint32)offsetof(XMACH_DEF::section, size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"offset", (qint32)offsetof(XMACH_DEF::section, offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"align", (qint32)offsetof(XMACH_DEF::section, align), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"reloff", (qint32)offsetof(XMACH_DEF::section, reloff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nreloc", (qint32)offsetof(XMACH_DEF::section, nreloc), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"flags", (qint32)offsetof(XMACH_DEF::section, flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"reserved1", (qint32)offsetof(XMACH_DEF::section, reserved1), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"reserved2", (qint32)offsetof(XMACH_DEF::section, reserved2), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_section_64) {
        listResult.append({"sectname", (qint32)offsetof(XMACH_DEF::section_64, sectname), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"segname", (qint32)offsetof(XMACH_DEF::section_64, segname), 16, XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        listResult.append({"addr", (qint32)offsetof(XMACH_DEF::section_64, addr), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
        listResult.append({"size", (qint32)offsetof(XMACH_DEF::section_64, size), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
        listResult.append({"offset", (qint32)offsetof(XMACH_DEF::section_64, offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"align", (qint32)offsetof(XMACH_DEF::section_64, align), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"reloff", (qint32)offsetof(XMACH_DEF::section_64, reloff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nreloc", (qint32)offsetof(XMACH_DEF::section_64, nreloc), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"flags", (qint32)offsetof(XMACH_DEF::section_64, flags), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"reserved1", (qint32)offsetof(XMACH_DEF::section_64, reserved1), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"reserved2", (qint32)offsetof(XMACH_DEF::section_64, reserved2), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"reserved3", (qint32)offsetof(XMACH_DEF::section_64, reserved3), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if ((nStructID == STRUCTID_dylib_command) || (nStructID == STRUCTID_dylinker_command) || (nStructID == STRUCTID_rpath_command)) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::load_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::load_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});

        qint32 nStrOffsetField = 8;  // dylinker_command.name / rpath_command.path

        if (nStructID == STRUCTID_dylib_command) {
            nStrOffsetField = (qint32)(offsetof(XMACH_DEF::dylib_command, _dylib) + offsetof(XMACH_DEF::dylib, name));
            listResult.append({"dylib.name", nStrOffsetField, 4, XFRECORD_FLAG_RELATIVE_OFFSET, VT_UINT32});
            listResult.append(
                {"dylib.timestamp", (qint32)(offsetof(XMACH_DEF::dylib_command, _dylib) + offsetof(XMACH_DEF::dylib, timestamp)), 4, XFRECORD_FLAG_UNIXTIME, VT_UINT32});
            listResult.append({"dylib.current_version", (qint32)(offsetof(XMACH_DEF::dylib_command, _dylib) + offsetof(XMACH_DEF::dylib, current_version)), 4,
                               XFRECORD_FLAG_NONE, VT_UINT32});
            listResult.append({"dylib.compatibility_version", (qint32)(offsetof(XMACH_DEF::dylib_command, _dylib) + offsetof(XMACH_DEF::dylib, compatibility_version)), 4,
                               XFRECORD_FLAG_NONE, VT_UINT32});
        } else if (nStructID == STRUCTID_dylinker_command) {
            listResult.append({"name", (qint32)offsetof(XMACH_DEF::dylinker_command, name), 4, XFRECORD_FLAG_RELATIVE_OFFSET, VT_UINT32});
        } else {
            listResult.append({"path", (qint32)offsetof(XMACH_DEF::rpath_command, path), 4, XFRECORD_FLAG_RELATIVE_OFFSET, VT_UINT32});
        }

        // Variable-length string: offset is relative to the start of the command
        bool bIsBigEndian = (getEndian() == ENDIAN_BIG);
        quint32 nCmdSize = read_uint32(xLoc.nLocation + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);
        quint32 nStrOffset = read_uint32(xLoc.nLocation + nStrOffsetField, bIsBigEndian);

        if ((nStrOffset >= 8) && (nCmdSize > nStrOffset) && ((nCmdSize - nStrOffset) <= 0x1000)) {
            listResult.append({"string", (qint32)nStrOffset, (qint32)(nCmdSize - nStrOffset), XFRECORD_FLAG_NONE, VT_CHAR_ARRAY});
        }
    } else if (nStructID == STRUCTID_symtab_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::symtab_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::symtab_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"symoff", (qint32)offsetof(XMACH_DEF::symtab_command, symoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nsyms", (qint32)offsetof(XMACH_DEF::symtab_command, nsyms), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"stroff", (qint32)offsetof(XMACH_DEF::symtab_command, stroff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"strsize", (qint32)offsetof(XMACH_DEF::symtab_command, strsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
    } else if (nStructID == STRUCTID_dysymtab_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::dysymtab_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::dysymtab_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"ilocalsym", (qint32)offsetof(XMACH_DEF::dysymtab_command, ilocalsym), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"nlocalsym", (qint32)offsetof(XMACH_DEF::dysymtab_command, nlocalsym), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"iextdefsym", (qint32)offsetof(XMACH_DEF::dysymtab_command, iextdefsym), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"nextdefsym", (qint32)offsetof(XMACH_DEF::dysymtab_command, nextdefsym), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"iundefsym", (qint32)offsetof(XMACH_DEF::dysymtab_command, iundefsym), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"nundefsym", (qint32)offsetof(XMACH_DEF::dysymtab_command, nundefsym), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"tocoff", (qint32)offsetof(XMACH_DEF::dysymtab_command, tocoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"ntoc", (qint32)offsetof(XMACH_DEF::dysymtab_command, ntoc), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"modtaboff", (qint32)offsetof(XMACH_DEF::dysymtab_command, modtaboff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nmodtab", (qint32)offsetof(XMACH_DEF::dysymtab_command, nmodtab), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"extrefsymoff", (qint32)offsetof(XMACH_DEF::dysymtab_command, extrefsymoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nextrefsyms", (qint32)offsetof(XMACH_DEF::dysymtab_command, nextrefsyms), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"indirectsymoff", (qint32)offsetof(XMACH_DEF::dysymtab_command, indirectsymoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nindirectsyms", (qint32)offsetof(XMACH_DEF::dysymtab_command, nindirectsyms), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"extreloff", (qint32)offsetof(XMACH_DEF::dysymtab_command, extreloff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nextrel", (qint32)offsetof(XMACH_DEF::dysymtab_command, nextrel), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"locreloff", (qint32)offsetof(XMACH_DEF::dysymtab_command, locreloff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"nlocrel", (qint32)offsetof(XMACH_DEF::dysymtab_command, nlocrel), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
    } else if (nStructID == STRUCTID_uuid_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::uuid_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::uuid_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"uuid", (qint32)offsetof(XMACH_DEF::uuid_command, uuid), 16, XFRECORD_FLAG_NONE, VT_BYTE_ARRAY});
    } else if (nStructID == STRUCTID_version_min_command) {
        // version/sdk are nibble-encoded X.Y.Z (xxxx.yy.zz)
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::version_min_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::version_min_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"version", (qint32)offsetof(XMACH_DEF::version_min_command, version), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sdk", (qint32)offsetof(XMACH_DEF::version_min_command, sdk), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_build_version_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::build_version_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::build_version_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"platform", (qint32)offsetof(XMACH_DEF::build_version_command, platform), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"minos", (qint32)offsetof(XMACH_DEF::build_version_command, minos), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"sdk", (qint32)offsetof(XMACH_DEF::build_version_command, sdk), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"ntools", (qint32)offsetof(XMACH_DEF::build_version_command, ntools), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
    } else if (nStructID == STRUCTID_source_version_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::source_version_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::source_version_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"version", (qint32)offsetof(XMACH_DEF::source_version_command, version), 8, XFRECORD_FLAG_NONE, VT_UINT64});
    } else if (nStructID == STRUCTID_entry_point_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::entry_point_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::entry_point_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"entryoff", (qint32)offsetof(XMACH_DEF::entry_point_command, entryoff), 8, XFRECORD_FLAG_OFFSET, VT_UINT64});
        listResult.append({"stacksize", (qint32)offsetof(XMACH_DEF::entry_point_command, stacksize), 8, XFRECORD_FLAG_SIZE, VT_UINT64});
    } else if ((nStructID == STRUCTID_encryption_info_command) || (nStructID == STRUCTID_encryption_info_command_64)) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::encryption_info_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::encryption_info_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"cryptoff", (qint32)offsetof(XMACH_DEF::encryption_info_command, cryptoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"cryptsize", (qint32)offsetof(XMACH_DEF::encryption_info_command, cryptsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"cryptid", (qint32)offsetof(XMACH_DEF::encryption_info_command, cryptid), 4, XFRECORD_FLAG_NONE, VT_UINT32});

        if (nStructID == STRUCTID_encryption_info_command_64) {
            listResult.append({"pad", (qint32)offsetof(XMACH_DEF::encryption_info_command_64, pad), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        }
    } else if (nStructID == STRUCTID_linkedit_data_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::linkedit_data_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::linkedit_data_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"dataoff", (qint32)offsetof(XMACH_DEF::linkedit_data_command, dataoff), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"datasize", (qint32)offsetof(XMACH_DEF::linkedit_data_command, datasize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
    } else if (nStructID == STRUCTID_dyld_info_command) {
        listResult.append({"cmd", (qint32)offsetof(XMACH_DEF::dyld_info_command, cmd), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"cmdsize", (qint32)offsetof(XMACH_DEF::dyld_info_command, cmdsize), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"rebase_off", (qint32)offsetof(XMACH_DEF::dyld_info_command, rebase_off), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"rebase_size", (qint32)offsetof(XMACH_DEF::dyld_info_command, rebase_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"bind_off", (qint32)offsetof(XMACH_DEF::dyld_info_command, bind_off), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"bind_size", (qint32)offsetof(XMACH_DEF::dyld_info_command, bind_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"weak_bind_off", (qint32)offsetof(XMACH_DEF::dyld_info_command, weak_bind_off), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"weak_bind_size", (qint32)offsetof(XMACH_DEF::dyld_info_command, weak_bind_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"lazy_bind_off", (qint32)offsetof(XMACH_DEF::dyld_info_command, lazy_bind_off), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"lazy_bind_size", (qint32)offsetof(XMACH_DEF::dyld_info_command, lazy_bind_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
        listResult.append({"export_off", (qint32)offsetof(XMACH_DEF::dyld_info_command, export_off), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"export_size", (qint32)offsetof(XMACH_DEF::dyld_info_command, export_size), 4, XFRECORD_FLAG_SIZE, VT_UINT32});
    } else if (nStructID == STRUCTID_nlist) {
        listResult.append({"n_strx", (qint32)offsetof(XMACH_DEF::nlist, n_strx), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"n_type", (qint32)offsetof(XMACH_DEF::nlist, n_type), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"n_sect", (qint32)offsetof(XMACH_DEF::nlist, n_sect), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"n_desc", (qint32)offsetof(XMACH_DEF::nlist, n_desc), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"n_value", (qint32)offsetof(XMACH_DEF::nlist, n_value), 4, XFRECORD_FLAG_ADDRESS, VT_UINT32});
    } else if (nStructID == STRUCTID_nlist_64) {
        listResult.append({"n_strx", (qint32)offsetof(XMACH_DEF::nlist_64, n_strx), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"n_type", (qint32)offsetof(XMACH_DEF::nlist_64, n_type), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"n_sect", (qint32)offsetof(XMACH_DEF::nlist_64, n_sect), 1, XFRECORD_FLAG_NONE, VT_UINT8});
        listResult.append({"n_desc", (qint32)offsetof(XMACH_DEF::nlist_64, n_desc), 2, XFRECORD_FLAG_NONE, VT_UINT16});
        listResult.append({"n_value", (qint32)offsetof(XMACH_DEF::nlist_64, n_value), 8, XFRECORD_FLAG_ADDRESS, VT_UINT64});
    } else if (nStructID == STRUCTID_string_table) {
        // Each row is one NUL-terminated string; the resolved text is also in listRowNames.
        listResult.append({"string", 0, 256, XFRECORD_FLAG_NONE, VT_ANSI});
    } else if (nStructID == STRUCTID_indirect_symbol) {
        // 32-bit index into the symbol table (top bits: LOCAL 0x80000000 / ABS 0x40000000).
        listResult.append({"symbol_index", 0, 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_function_starts) {
        // Rows are variable-length ULEB128 deltas with no fixed columns; the decoded
        // absolute address is provided as an extra column instead.
    } else if (nStructID == STRUCTID_data_in_code) {
        listResult.append({"offset", (qint32)offsetof(XMACH_DEF::data_in_code_entry, offset), 4, XFRECORD_FLAG_OFFSET, VT_UINT32});
        listResult.append({"length", (qint32)offsetof(XMACH_DEF::data_in_code_entry, length), 2, XFRECORD_FLAG_SIZE, VT_UINT16});
        listResult.append({"kind", (qint32)offsetof(XMACH_DEF::data_in_code_entry, kind), 2, XFRECORD_FLAG_NONE, VT_UINT16});
    } else if (nStructID == STRUCTID_chained_fixups_header) {
        listResult.append({"fixups_version", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, fixups_version), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"starts_offset", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, starts_offset), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"imports_offset", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, imports_offset), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"symbols_offset", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, symbols_offset), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"imports_count", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, imports_count), 4, XFRECORD_FLAG_COUNT, VT_UINT32});
        listResult.append({"imports_format", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, imports_format), 4, XFRECORD_FLAG_NONE, VT_UINT32});
        listResult.append({"symbols_format", (qint32)offsetof(XMACH_DEF::dyld_chained_fixups_header, symbols_format), 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_chained_import) {
        // Packed bitfield {lib_ordinal:8, weak_import:1, name_offset:23}; symbol name is in listRowNames.
        listResult.append({"import", 0, 4, XFRECORD_FLAG_NONE, VT_UINT32});
    } else if (nStructID == STRUCTID_export) {
        // Synthetic rows from the export trie: name in listRowNames, address in an extra column.
    }

    return listResult;
}

void XMACH::_appendTypedLoadCommand(QList<XFHEADER> &listResult, const XFSTRUCT &xfStruct, qint64 nCommandOffset, quint32 nCmd, const QString &sParentTag,
                                    PDSTRUCT *pPdStruct)
{
    Q_UNUSED(pPdStruct)

    quint32 nChildStructID = STRUCTID_UNKNOWN;

    if ((nCmd == XMACH_DEF::S_LC_ID_DYLIB) || (nCmd == XMACH_DEF::S_LC_LOAD_DYLIB) || (nCmd == XMACH_DEF::S_LC_LOAD_WEAK_DYLIB) ||
        (nCmd == XMACH_DEF::S_LC_REEXPORT_DYLIB) || (nCmd == XMACH_DEF::S_LC_LAZY_LOAD_DYLIB) || (nCmd == XMACH_DEF::S_LC_LOAD_UPWARD_DYLIB)) {
        nChildStructID = STRUCTID_dylib_command;
    } else if ((nCmd == XMACH_DEF::S_LC_ID_DYLINKER) || (nCmd == XMACH_DEF::S_LC_LOAD_DYLINKER) || (nCmd == XMACH_DEF::S_LC_DYLD_ENVIRONMENT)) {
        nChildStructID = STRUCTID_dylinker_command;
    } else if (nCmd == XMACH_DEF::S_LC_RPATH) {
        nChildStructID = STRUCTID_rpath_command;
    } else if (nCmd == XMACH_DEF::S_LC_SYMTAB) {
        nChildStructID = STRUCTID_symtab_command;
    } else if (nCmd == XMACH_DEF::S_LC_DYSYMTAB) {
        nChildStructID = STRUCTID_dysymtab_command;
    } else if (nCmd == XMACH_DEF::S_LC_UUID) {
        nChildStructID = STRUCTID_uuid_command;
    } else if ((nCmd == XMACH_DEF::S_LC_VERSION_MIN_MACOSX) || (nCmd == XMACH_DEF::S_LC_VERSION_MIN_IPHONEOS) || (nCmd == XMACH_DEF::S_LC_VERSION_MIN_TVOS) ||
               (nCmd == XMACH_DEF::S_LC_VERSION_MIN_WATCHOS)) {
        nChildStructID = STRUCTID_version_min_command;
    } else if (nCmd == XMACH_DEF::S_LC_BUILD_VERSION) {
        nChildStructID = STRUCTID_build_version_command;
    } else if (nCmd == XMACH_DEF::S_LC_SOURCE_VERSION) {
        nChildStructID = STRUCTID_source_version_command;
    } else if (nCmd == XMACH_DEF::S_LC_MAIN) {
        nChildStructID = STRUCTID_entry_point_command;
    } else if (nCmd == XMACH_DEF::S_LC_ENCRYPTION_INFO) {
        nChildStructID = STRUCTID_encryption_info_command;
    } else if (nCmd == XMACH_DEF::S_LC_ENCRYPTION_INFO_64) {
        nChildStructID = STRUCTID_encryption_info_command_64;
    } else if ((nCmd == XMACH_DEF::S_LC_CODE_SIGNATURE) || (nCmd == XMACH_DEF::S_LC_SEGMENT_SPLIT_INFO) || (nCmd == XMACH_DEF::S_LC_FUNCTION_STARTS) ||
               (nCmd == XMACH_DEF::S_LC_DATA_IN_CODE) || (nCmd == XMACH_DEF::S_LC_DYLIB_CODE_SIGN_DRS) || (nCmd == XMACH_DEF::S_LC_LINKER_OPTIMIZATION_HINT) ||
               (nCmd == XMACH_DEF::S_LC_DYLD_EXPORTS_TRIE) || (nCmd == XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS) || (nCmd == XMACH_DEF::S_LC_ATOM_INFO)) {
        nChildStructID = STRUCTID_linkedit_data_command;
    } else if ((nCmd == XMACH_DEF::S_LC_DYLD_INFO) || (nCmd == XMACH_DEF::S_LC_DYLD_INFO_ONLY)) {
        nChildStructID = STRUCTID_dyld_info_command;
    }

    if (nChildStructID == STRUCTID_UNKNOWN) {
        return;
    }

    bool bIsBigEndian = (xfStruct.pMemoryMap->endian == ENDIAN_BIG);
    quint32 nCmdSize = read_uint32(nCommandOffset + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);

    XLOC commandLoc = offsetToLoc(nCommandOffset);

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = xfStruct.fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(nChildStructID);
    xfHeader.xLoc = commandLoc;
    xfHeader.nSize = nCmdSize;
    xfHeader.xfType = XFTYPE_HEADER;
    xfHeader.listFields = getXFRecords(xfStruct.fileType, nChildStructID, commandLoc);
    xfHeader.listDataSt.append({0, 0, XFDATASTYPE_LIST, _TABLE_XMACH_LoadCommandTypes, sizeof(_TABLE_XMACH_LoadCommandTypes) / sizeof(XBinary::XIDSTRING)});
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(nChildStructID), xfHeader.sParentTag);
    listResult.append(xfHeader);

    // The sub-tables below re-derive their offsets from the first matching load
    // command, so only attach them to that first command; a malformed file with a
    // duplicate LC would otherwise get a second, identical (colliding-tag) node.
    bool bIsFirstOfCmd = (getCommandRecordOffset(nCmd, 0) == nCommandOffset);

    if (nChildStructID == STRUCTID_symtab_command) {
        // Symbol table child
        quint32 nSymOff = read_uint32(nCommandOffset + offsetof(XMACH_DEF::symtab_command, symoff), bIsBigEndian);
        quint32 nSyms = read_uint32(nCommandOffset + offsetof(XMACH_DEF::symtab_command, nsyms), bIsBigEndian);

        bool bIs64 = (xfStruct.pMemoryMap->mode == MODE_64);
        qint32 nSymbolStructID = bIs64 ? STRUCTID_nlist_64 : STRUCTID_nlist;
        qint32 nSymbolSize = bIs64 ? (qint32)sizeof(XMACH_DEF::nlist_64) : (qint32)sizeof(XMACH_DEF::nlist);
        qint32 nNumberOfSymbols = (qint32)qMin(nSyms, (quint32)0x10000);

        if ((nSymOff > 0) && (nNumberOfSymbols > 0) && checkOffsetSize(nSymOff, (qint64)nNumberOfSymbols * nSymbolSize)) {
            XFHEADER xfSymbolTable = {};
            xfSymbolTable.sParentTag = xfHeader.sTag;
            xfSymbolTable.fileType = xfStruct.fileType;
            xfSymbolTable.structID = static_cast<XBinary::STRUCTID>(nSymbolStructID);
            xfSymbolTable.xLoc = offsetToLoc(nSymOff);
            xfSymbolTable.nSize = nSymbolSize;
            xfSymbolTable.xfType = XFTYPE_TABLE;
            xfSymbolTable.listFields = getXFRecords(xfStruct.fileType, nSymbolStructID, xfSymbolTable.xLoc);

            for (qint32 i = 0; i < nNumberOfSymbols; i++) {
                xfSymbolTable.listRowLocations.append((qint64)nSymOff + (qint64)i * nSymbolSize);
            }

            xfSymbolTable.sTag = xfHeaderToTag(xfSymbolTable, structIDToString(nSymbolStructID), xfSymbolTable.sParentTag);
            listResult.append(xfSymbolTable);
        }

        // String table (symbol name pool) referenced by symoff/stroff.
        XFHEADER xfStringTable = {};
        if (bIsFirstOfCmd && _makeStringTable(&xfStringTable, xfStruct.fileType, xfHeader.sTag)) {
            listResult.append(xfStringTable);
        }
    } else if (nChildStructID == STRUCTID_dysymtab_command) {
        // Indirect symbol table (used by __stubs/__got to name imports).
        XFHEADER xfIndirect = {};
        if (bIsFirstOfCmd && _makeIndirectSymbolTable(&xfIndirect, xfStruct.fileType, xfHeader.sTag)) {
            listResult.append(xfIndirect);
        }
    } else if ((nChildStructID == STRUCTID_linkedit_data_command) && bIsFirstOfCmd) {
        // Decode the __LINKEDIT payload that this specific command points at.
        if (nCmd == XMACH_DEF::S_LC_FUNCTION_STARTS) {
            XFHEADER xfFunctionStarts = {};
            if (_makeFunctionStarts(&xfFunctionStarts, xfStruct.fileType, xfHeader.sTag)) {
                listResult.append(xfFunctionStarts);
            }
        } else if (nCmd == XMACH_DEF::S_LC_DATA_IN_CODE) {
            XFHEADER xfDataInCode = {};
            if (_makeDataInCode(&xfDataInCode, xfStruct.fileType, xfHeader.sTag)) {
                listResult.append(xfDataInCode);
            }
        } else if (nCmd == XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS) {
            XFHEADER xfChainedHeader = {};
            if (_makeChainedFixupsHeader(&xfChainedHeader, xfStruct.fileType, xfHeader.sTag)) {
                listResult.append(xfChainedHeader);
            }
            XFHEADER xfChainedImports = {};
            if (_makeChainedImports(&xfChainedImports, xfStruct.fileType, xfHeader.sTag)) {
                listResult.append(xfChainedImports);
            }
        } else if (nCmd == XMACH_DEF::S_LC_DYLD_EXPORTS_TRIE) {
            XFHEADER xfExport = {};
            if (_makeExportTable(&xfExport, xfStruct.fileType, xfHeader.sTag)) {
                listResult.append(xfExport);
            }
        }
    } else if ((nChildStructID == STRUCTID_dyld_info_command) && bIsFirstOfCmd) {
        // Classic dyld info: surface its export trie the same way.
        XFHEADER xfExport = {};
        if (_makeExportTable(&xfExport, xfStruct.fileType, xfHeader.sTag)) {
            listResult.append(xfExport);
        }
    }
}

bool XMACH::_makeStringTable(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    OFFSETSIZE osStr = getStringTableOffsetSize();

    if ((osStr.nOffset <= 0) || (osStr.nSize <= 0) || !checkOffsetSize(osStr.nOffset, 1)) {
        return false;
    }

    qint64 nBlobEnd = qMin(osStr.nOffset + osStr.nSize, getSize());
    qint64 nBlobSize = nBlobEnd - osStr.nOffset;

    if (nBlobSize <= 0) {
        return false;
    }

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_string_table);
    xfHeader.xLoc = offsetToLoc(osStr.nOffset);
    xfHeader.nSize = 1;  // variable-length rows; stride is nominal
    xfHeader.xfType = XFTYPE_TABLE;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_string_table, xfHeader.xLoc);

    QByteArray baBlob = read_array(osStr.nOffset, nBlobSize);

    const qint32 nMaxRows = 0x10000;
    qint32 nPos = 0;
    qint32 nCount = 0;

    while ((nPos < baBlob.size()) && (nCount < nMaxRows)) {
        qint32 nZero = baBlob.indexOf('\0', nPos);

        if (nZero < 0) {
            nZero = baBlob.size();
        }

        QString sString = QString::fromLatin1(baBlob.constData() + nPos, nZero - nPos);
        xfHeader.listRowLocations.append(osStr.nOffset + nPos);
        xfHeader.listRowNames.append(sString);

        nPos = nZero + 1;
        nCount++;
    }

    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_string_table), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

bool XMACH::_makeIndirectSymbolTable(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    XMACH_DEF::dysymtab_command dysymtab = get_dysymtab();

    if ((dysymtab.indirectsymoff == 0) || (dysymtab.nindirectsyms == 0)) {
        return false;
    }

    qint32 nCount = (qint32)qMin(dysymtab.nindirectsyms, (quint32)0x10000);

    if (!checkOffsetSize(dysymtab.indirectsymoff, (qint64)nCount * 4)) {
        return false;
    }

    bool bIs64 = is64();
    OFFSETSIZE osStr = getStringTableOffsetSize();
    QList<NLIST_RECORD> listNlist = getNlistRecords();

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_indirect_symbol);
    xfHeader.xLoc = offsetToLoc(dysymtab.indirectsymoff);
    xfHeader.nSize = 4;
    xfHeader.xfType = XFTYPE_TABLE;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_indirect_symbol, xfHeader.xLoc);
    Q_UNUSED(bIs64)

    bool bIsBigEndian = (getEndian() == ENDIAN_BIG);
    XFCOLUMN columnSymbol;
    columnSymbol.sName = tr("Symbol");

    for (qint32 i = 0; i < nCount; i++) {
        qint64 nRowOffset = dysymtab.indirectsymoff + (qint64)i * 4;
        quint32 nValue = read_uint32(nRowOffset, bIsBigEndian);
        xfHeader.listRowLocations.append(nRowOffset);
        columnSymbol.listValues.append(getIndexSymbolName(nValue, &listNlist, osStr.nOffset, osStr.nSize));
    }

    xfHeader.listExtraColumns.append(columnSymbol);
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_indirect_symbol), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

bool XMACH::_makeFunctionStarts(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_FUNCTION_STARTS);

    if ((led.dataoff == 0) || (led.datasize == 0) || !checkOffsetSize(led.dataoff, led.datasize)) {
        return false;
    }

    // Bound the ULEB walk: a real function-starts blob is a few KB, so cap the
    // parsed span to keep a crafted multi-MB __LINKEDIT from exhausting memory.
    qint64 nParseSize = qMin((qint64)led.datasize, (qint64)0x100000);
    QList<FUNCTION_RECORD> listFunctions = getFunctionRecords(led.dataoff, nParseSize);

    if (listFunctions.isEmpty()) {
        return false;
    }

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_function_starts);
    xfHeader.xLoc = offsetToLoc(led.dataoff);
    xfHeader.nSize = 1;  // variable-length ULEB rows
    xfHeader.xfType = XFTYPE_TABLE;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_function_starts, xfHeader.xLoc);

    XFCOLUMN columnAddress;
    columnAddress.sName = tr("Address");

    qint32 nCount = qMin(listFunctions.count(), 0x10000);

    for (qint32 i = 0; i < nCount; i++) {
        xfHeader.listRowLocations.append(listFunctions.at(i).nDataOffset);
        columnAddress.listValues.append(valueToHexEx((quint64)listFunctions.at(i).nFunctionAddress));
    }

    xfHeader.listExtraColumns.append(columnAddress);
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_function_starts), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

bool XMACH::_makeDataInCode(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DATA_IN_CODE);

    if ((led.dataoff == 0) || (led.datasize == 0) || !checkOffsetSize(led.dataoff, led.datasize)) {
        return false;
    }

    qint32 nEntrySize = (qint32)sizeof(XMACH_DEF::data_in_code_entry);
    qint32 nCount = (qint32)qMin((qint64)led.datasize / nEntrySize, (qint64)0x10000);

    if (nCount <= 0) {
        return false;
    }

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_data_in_code);
    xfHeader.xLoc = offsetToLoc(led.dataoff);
    xfHeader.nSize = nEntrySize;
    xfHeader.xfType = XFTYPE_TABLE;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_data_in_code, xfHeader.xLoc);
    xfHeader.listDataSt.append({2, 0, XFDATASTYPE_LIST, _TABLE_XMACH_DICEKinds, sizeof(_TABLE_XMACH_DICEKinds) / sizeof(XBinary::XIDSTRING)});

    for (qint32 i = 0; i < nCount; i++) {
        xfHeader.listRowLocations.append(led.dataoff + (qint64)i * nEntrySize);
    }

    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_data_in_code), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

bool XMACH::_makeChainedFixupsHeader(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS);

    if ((led.dataoff == 0) || (led.datasize == 0) || !checkOffsetSize(led.dataoff, (qint64)sizeof(XMACH_DEF::dyld_chained_fixups_header))) {
        return false;
    }

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_chained_fixups_header);
    xfHeader.xLoc = offsetToLoc(led.dataoff);
    xfHeader.nSize = (qint64)sizeof(XMACH_DEF::dyld_chained_fixups_header);
    xfHeader.xfType = XFTYPE_HEADER;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_chained_fixups_header, xfHeader.xLoc);
    xfHeader.listDataSt.append({5, 0, XFDATASTYPE_LIST, _TABLE_XMACH_DyldChainedImports, sizeof(_TABLE_XMACH_DyldChainedImports) / sizeof(XBinary::XIDSTRING)});
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_chained_fixups_header), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

bool XMACH::_makeChainedImports(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS);

    if ((led.dataoff == 0) || (led.datasize == 0) || !checkOffsetSize(led.dataoff, (qint64)sizeof(XMACH_DEF::dyld_chained_fixups_header))) {
        return false;
    }

    XMACH_DEF::dyld_chained_fixups_header header = _read_dyld_chained_fixups_header(led.dataoff);

    if (header.imports_count == 0) {
        return false;
    }

    // Row stride and name-offset layout depend on imports_format:
    //  IMPORT       (1,  4B): {lib_ordinal:8,  weak:1, name_offset:23}
    //  IMPORT_ADDEND(2,  8B): same low word + qint32 addend
    //  ADDEND64     (3, 16B): {lib_ordinal:16, weak:1, reserved:15, name_offset:32} + quint64 addend
    // so for format 3 name_offset is the HIGH 32-bit word (bits 32..63), read unshifted.
    qint32 nImportSize = 4;
    bool bIsAddend64 = (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT_ADDEND64);
    if (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT_ADDEND) {
        nImportSize = 8;
    } else if (bIsAddend64) {
        nImportSize = 16;
    }

    qint64 nImportsOffset = led.dataoff + header.imports_offset;
    qint64 nSymbolsOffset = led.dataoff + header.symbols_offset;
    qint32 nCount = (qint32)qMin(header.imports_count, (quint32)0x10000);

    if (!checkOffsetSize(nImportsOffset, (qint64)nCount * nImportSize)) {
        return false;
    }

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_chained_import);
    xfHeader.xLoc = offsetToLoc(nImportsOffset);
    xfHeader.nSize = nImportSize;
    xfHeader.xfType = XFTYPE_TABLE;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_chained_import, xfHeader.xLoc);

    bool bIsBigEndian = (getEndian() == ENDIAN_BIG);
    XFCOLUMN columnSymbol;
    columnSymbol.sName = tr("Symbol");

    for (qint32 i = 0; i < nCount; i++) {
        qint64 nRowOffset = nImportsOffset + (qint64)i * nImportSize;
        quint32 nNameOffset = 0;

        if (bIsAddend64) {
            nNameOffset = read_uint32(nRowOffset + 4, bIsBigEndian);
        } else {
            nNameOffset = read_uint32(nRowOffset, bIsBigEndian) >> 9;
        }

        xfHeader.listRowLocations.append(nRowOffset);

        QString sSymbol;
        if (checkOffsetSize(nSymbolsOffset + nNameOffset, 1)) {
            sSymbol = read_ansiString(nSymbolsOffset + nNameOffset, 256);
        }
        columnSymbol.listValues.append(sSymbol);
    }

    xfHeader.listExtraColumns.append(columnSymbol);
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_chained_import), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

bool XMACH::_makeExportTable(XFHEADER *pResult, FT fileType, const QString &sParentTag)
{
    QVector<XEXPORT_STRUCT> listExports = getExportStructs();

    if (listExports.isEmpty()) {
        return false;
    }

    XFHEADER xfHeader = {};
    xfHeader.sParentTag = sParentTag;
    xfHeader.fileType = fileType;
    xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_export);
    xfHeader.xLoc = offsetToLoc(listExports.at(0).nOffset);
    xfHeader.nSize = 0;  // synthetic rows
    xfHeader.xfType = XFTYPE_TABLE;
    xfHeader.listFields = getXFRecords(fileType, STRUCTID_export, xfHeader.xLoc);

    XFCOLUMN columnAddress;
    columnAddress.sName = tr("Address");

    qint32 nCount = listExports.count();

    for (qint32 i = 0; i < nCount; i++) {
        xfHeader.listRowLocations.append(listExports.at(i).nOffset);
        xfHeader.listRowNames.append(listExports.at(i).sFunction);
        columnAddress.listValues.append(valueToHexEx((quint64)listExports.at(i).nAddress));
    }

    xfHeader.listExtraColumns.append(columnAddress);
    xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_export), xfHeader.sParentTag);
    *pResult = xfHeader;

    return true;
}

QList<XBinary::XFHEADER> XMACH::getXFHeaders(const XFSTRUCT &xfStruct, PDSTRUCT *pPdStruct)
{
    Q_UNUSED(pPdStruct)

    QList<XBinary::XFHEADER> listResult;

    quint32 nStructID = xfStruct.nStructID;

    if (nStructID == 0) {
        XFSTRUCT _xfStruct = xfStruct;

        if (xfStruct.pMemoryMap->mode == MODE_64) {
            _xfStruct.nStructID = STRUCTID_mach_header_64;
        } else {
            _xfStruct.nStructID = STRUCTID_mach_header;
        }

        _xfStruct.xLoc = offsetToLoc(0);

        listResult.append(getXFHeaders(_xfStruct, pPdStruct));
    } else if ((nStructID == STRUCTID_mach_header) || (nStructID == STRUCTID_mach_header_64)) {
        bool bIs64 = (nStructID == STRUCTID_mach_header_64);
        XLOC headerLoc = xfStruct.xLoc;

        XFHEADER xfHeader = {};
        xfHeader.fileType = xfStruct.fileType;
        xfHeader.structID = static_cast<XBinary::STRUCTID>(nStructID);
        xfHeader.xLoc = headerLoc;
        xfHeader.nSize = bIs64 ? (qint64)sizeof(XMACH_DEF::mach_header_64) : (qint64)sizeof(XMACH_DEF::mach_header);
        xfHeader.xfType = XFTYPE_HEADER;
        xfHeader.listFields = getXFRecords(xfStruct.fileType, nStructID, headerLoc);
        xfHeader.listDataSt.append({0, 0, XFDATASTYPE_LIST, _TABLE_XMACH_HeaderMagics, sizeof(_TABLE_XMACH_HeaderMagics) / sizeof(XBinary::XIDSTRING)});
        xfHeader.listDataSt.append({1, 0, XFDATASTYPE_LIST, _TABLE_XMACH_HeaderCpuTypes, sizeof(_TABLE_XMACH_HeaderCpuTypes) / sizeof(XBinary::XIDSTRING)});
        xfHeader.listDataSt.append({3, 0, XFDATASTYPE_LIST, _TABLE_XMACH_HeaderFileTypes, sizeof(_TABLE_XMACH_HeaderFileTypes) / sizeof(XBinary::XIDSTRING)});
        xfHeader.listDataSt.append({6, 0xFFFFFFFF, XFDATASTYPE_FLAGS, _TABLE_XMACH_HeaderFlags, sizeof(_TABLE_XMACH_HeaderFlags) / sizeof(XBinary::XIDSTRING)});
        xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(nStructID), xfHeader.sParentTag);

        listResult.append(xfHeader);

        if (xfStruct.bIsParent) {
            qint64 nHeaderOffset = locToOffset(xfStruct.pMemoryMap, headerLoc);
            qint64 nCommandsOffset = 0;
            qint32 nCommandCount = 0;

            if (bIs64) {
                XMACH_DEF::mach_header_64 mh = _read_mach_header_64(nHeaderOffset);
                nCommandsOffset = nHeaderOffset + sizeof(XMACH_DEF::mach_header_64);
                nCommandCount = mh.ncmds;
            } else {
                XMACH_DEF::mach_header mh = _read_mach_header(nHeaderOffset);
                nCommandsOffset = nHeaderOffset + sizeof(XMACH_DEF::mach_header);
                nCommandCount = mh.ncmds;
            }

            if (nCommandCount > 0) {
                XFSTRUCT _xfStruct = xfStruct;
                _xfStruct.sParent = xfHeader.sTag;
                _xfStruct.nStructID = STRUCTID_load_command;
                _xfStruct.xLoc = offsetToLoc(nCommandsOffset);
                _xfStruct.nCount = nCommandCount;

                listResult.append(getXFHeaders(_xfStruct, pPdStruct));
            }
        }
    } else if (nStructID == STRUCTID_load_command) {
        qint64 nCurrentOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint32 nCommandCount = xfStruct.nCount;
        qint64 nFileSize = getSize();
        bool bIsBigEndian = (xfStruct.pMemoryMap->endian == ENDIAN_BIG);

        XFHEADER xfHeader = {};
        xfHeader.sParentTag = xfStruct.sParent;
        xfHeader.fileType = xfStruct.fileType;
        xfHeader.structID = static_cast<XBinary::STRUCTID>(STRUCTID_load_command);
        xfHeader.xLoc = xfStruct.xLoc;
        xfHeader.xfType = XFTYPE_TABLE;
        xfHeader.listFields = getXFRecords(xfStruct.fileType, STRUCTID_load_command, xfStruct.xLoc);
        xfHeader.listDataSt.append({0, 0, XFDATASTYPE_LIST, _TABLE_XMACH_LoadCommandTypes, sizeof(_TABLE_XMACH_LoadCommandTypes) / sizeof(XBinary::XIDSTRING)});

        for (qint32 i = 0; i < nCommandCount; i++) {
            if ((nCurrentOffset + (qint64)sizeof(XMACH_DEF::load_command)) > nFileSize) {
                break;
            }

            xfHeader.listRowLocations.append(nCurrentOffset);

            quint32 nCmdSize = read_uint32(nCurrentOffset + offsetof(XMACH_DEF::load_command, cmdsize), bIsBigEndian);

            if (nCmdSize < sizeof(XMACH_DEF::load_command)) {
                break;
            }

            nCurrentOffset += nCmdSize;
        }

        xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(STRUCTID_load_command), xfHeader.sParentTag);

        listResult.append(xfHeader);

        if (xfStruct.bIsParent) {
            for (qint32 i = 0; i < xfHeader.listRowLocations.count(); i++) {
                qint64 nRowOffset = xfHeader.listRowLocations.at(i);
                quint32 nCmd = read_uint32(nRowOffset + offsetof(XMACH_DEF::load_command, cmd), bIsBigEndian);

                if ((nCmd == XMACH_DEF::S_LC_SEGMENT) || (nCmd == XMACH_DEF::S_LC_SEGMENT_64)) {
                    XFSTRUCT _xfStruct = xfStruct;
                    _xfStruct.sParent = xfHeader.sTag;
                    _xfStruct.nStructID = (nCmd == XMACH_DEF::S_LC_SEGMENT_64) ? STRUCTID_segment_command_64 : STRUCTID_segment_command;
                    _xfStruct.xLoc = offsetToLoc(nRowOffset);
                    _xfStruct.nSize = (nCmd == XMACH_DEF::S_LC_SEGMENT_64) ? sizeof(XMACH_DEF::segment_command_64) : sizeof(XMACH_DEF::segment_command);

                    listResult.append(getXFHeaders(_xfStruct, pPdStruct));
                } else {
                    _appendTypedLoadCommand(listResult, xfStruct, nRowOffset, nCmd, xfHeader.sTag, pPdStruct);
                }
            }
        }
    } else if ((nStructID == STRUCTID_segment_command) || (nStructID == STRUCTID_segment_command_64)) {
        bool bIs64 = (nStructID == STRUCTID_segment_command_64);
        qint64 nStructSize = bIs64 ? sizeof(XMACH_DEF::segment_command_64) : sizeof(XMACH_DEF::segment_command);
        qint32 nSectionStructID = bIs64 ? STRUCTID_section_64 : STRUCTID_section;
        qint32 nSectionSize = bIs64 ? sizeof(XMACH_DEF::section_64) : sizeof(XMACH_DEF::section);
        bool bIsBigEndian = (xfStruct.pMemoryMap->endian == ENDIAN_BIG);

        XFHEADER xfHeader = {};
        xfHeader.sParentTag = xfStruct.sParent;
        xfHeader.fileType = xfStruct.fileType;
        xfHeader.structID = static_cast<XBinary::STRUCTID>(nStructID);
        xfHeader.xLoc = xfStruct.xLoc;
        xfHeader.nSize = nStructSize;
        xfHeader.xfType = XFTYPE_HEADER;
        xfHeader.listFields = getXFRecords(xfStruct.fileType, nStructID, xfStruct.xLoc);
        xfHeader.listDataSt.append({0, 0, XFDATASTYPE_LIST, _TABLE_XMACH_LoadCommandTypes, sizeof(_TABLE_XMACH_LoadCommandTypes) / sizeof(XBinary::XIDSTRING)});
        xfHeader.listDataSt.append({7, 0xFFFFFFFF, XFDATASTYPE_FLAGS, _TABLE_XMACH_VMProtections, sizeof(_TABLE_XMACH_VMProtections) / sizeof(XBinary::XIDSTRING)});
        xfHeader.listDataSt.append({8, 0xFFFFFFFF, XFDATASTYPE_FLAGS, _TABLE_XMACH_VMProtections, sizeof(_TABLE_XMACH_VMProtections) / sizeof(XBinary::XIDSTRING)});
        xfHeader.sTag = xfHeaderToTag(xfHeader, structIDToString(nStructID), xfHeader.sParentTag);

        listResult.append(xfHeader);
        if (xfStruct.bIsParent) {
            qint64 nSegmentOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);

            if (nSegmentOffset != -1) {
                quint32 nCmdSize = read_uint32(nSegmentOffset + offsetof(XMACH_DEF::segment_command, cmdsize), bIsBigEndian);
                quint32 nNumberOfSections = 0;

                if (bIs64) {
                    nNumberOfSections = read_uint32(nSegmentOffset + offsetof(XMACH_DEF::segment_command_64, nsects), bIsBigEndian);
                } else {
                    nNumberOfSections = read_uint32(nSegmentOffset + offsetof(XMACH_DEF::segment_command, nsects), bIsBigEndian);
                }

                if (nCmdSize < (quint32)nStructSize) {
                    nNumberOfSections = 0;
                } else {
                    quint32 nMaxSections = (nCmdSize - (quint32)nStructSize) / (quint32)nSectionSize;

                    if (nNumberOfSections > nMaxSections) {
                        nNumberOfSections = nMaxSections;
                    }
                }

                qint64 nSectionOffset = nSegmentOffset + nStructSize;

                if ((nNumberOfSections > 0) && checkOffsetSize(nSectionOffset, (qint64)nNumberOfSections * nSectionSize)) {
                    XFHEADER xfSectionTable = {};
                    xfSectionTable.sParentTag = xfHeader.sTag;
                    xfSectionTable.fileType = xfStruct.fileType;
                    xfSectionTable.structID = static_cast<XBinary::STRUCTID>(nSectionStructID);
                    xfSectionTable.xLoc = offsetToLoc(nSectionOffset);
                    xfSectionTable.nSize = nSectionSize;
                    xfSectionTable.xfType = XFTYPE_TABLE;
                    xfSectionTable.listFields = getXFRecords(xfStruct.fileType, nSectionStructID, xfSectionTable.xLoc);
                    xfSectionTable.listDataSt.append({8, XMACH_DEF::S_SECTION_TYPE, XFDATASTYPE_LIST, _TABLE_XMACH_SectionFlagsTypes,
                                                      sizeof(_TABLE_XMACH_SectionFlagsTypes) / sizeof(XBinary::XIDSTRING), QString("type")});
                    xfSectionTable.listDataSt.append({8, XMACH_DEF::S_SECTION_ATTRIBUTES_SYS | XMACH_DEF::S_SECTION_ATTRIBUTES_USR, XFDATASTYPE_FLAGS,
                                                      _TABLE_XMACH_SectionAttributes, sizeof(_TABLE_XMACH_SectionAttributes) / sizeof(XBinary::XIDSTRING),
                                                      QString("attributes")});

                    for (qint32 i = 0; i < (qint32)nNumberOfSections; i++) {
                        qint64 nRowOffset = nSectionOffset + i * nSectionSize;
                        xfSectionTable.listRowLocations.append(nRowOffset);
                        xfSectionTable.listRowNames.append(read_ansiString(nRowOffset, 16));
                    }

                    xfSectionTable.sTag = xfHeaderToTag(xfSectionTable, structIDToString(nSectionStructID), xfSectionTable.sParentTag);
                    listResult.append(xfSectionTable);
                }
            }
        }
    } else if ((nStructID == STRUCTID_section) || (nStructID == STRUCTID_section_64)) {
        bool bIs64 = (nStructID == STRUCTID_section_64);
        qint32 nSectionSize = bIs64 ? sizeof(XMACH_DEF::section_64) : sizeof(XMACH_DEF::section);
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint32 nRows = xfStruct.nCount;

        if ((nOffset != -1) && (nRows > 0)) {
            XFHEADER xfSectionTable = {};
            xfSectionTable.sParentTag = xfStruct.sParent;
            xfSectionTable.fileType = xfStruct.fileType;
            xfSectionTable.structID = static_cast<XBinary::STRUCTID>(nStructID);
            xfSectionTable.xLoc = xfStruct.xLoc;
            xfSectionTable.nSize = nSectionSize;
            xfSectionTable.xfType = XFTYPE_TABLE;
            xfSectionTable.listFields = getXFRecords(xfStruct.fileType, nStructID, xfStruct.xLoc);
            xfSectionTable.listDataSt.append({8, XMACH_DEF::S_SECTION_TYPE, XFDATASTYPE_LIST, _TABLE_XMACH_SectionFlagsTypes,
                                              sizeof(_TABLE_XMACH_SectionFlagsTypes) / sizeof(XBinary::XIDSTRING), QString("type")});
            xfSectionTable.listDataSt.append({8, XMACH_DEF::S_SECTION_ATTRIBUTES_SYS | XMACH_DEF::S_SECTION_ATTRIBUTES_USR, XFDATASTYPE_FLAGS,
                                              _TABLE_XMACH_SectionAttributes, sizeof(_TABLE_XMACH_SectionAttributes) / sizeof(XBinary::XIDSTRING),
                                              QString("attributes")});

            for (qint32 i = 0; i < nRows; i++) {
                qint64 nRowOffset = nOffset + i * nSectionSize;

                if (!checkOffsetSize(nRowOffset, nSectionSize)) {
                    break;
                }

                xfSectionTable.listRowLocations.append(nRowOffset);
                xfSectionTable.listRowNames.append(read_ansiString(nRowOffset, 16));
            }

            xfSectionTable.sTag = xfHeaderToTag(xfSectionTable, structIDToString(nStructID), xfSectionTable.sParentTag);
            listResult.append(xfSectionTable);
        }
    } else if ((nStructID == STRUCTID_dylib_command) || (nStructID == STRUCTID_dylinker_command) || (nStructID == STRUCTID_rpath_command) ||
               (nStructID == STRUCTID_symtab_command) || (nStructID == STRUCTID_dysymtab_command) || (nStructID == STRUCTID_uuid_command) ||
               (nStructID == STRUCTID_version_min_command) || (nStructID == STRUCTID_build_version_command) || (nStructID == STRUCTID_source_version_command) ||
               (nStructID == STRUCTID_entry_point_command) || (nStructID == STRUCTID_encryption_info_command) || (nStructID == STRUCTID_encryption_info_command_64) ||
               (nStructID == STRUCTID_linkedit_data_command) || (nStructID == STRUCTID_dyld_info_command)) {
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);

        if (nOffset != -1) {
            bool bIsBigEndian = (xfStruct.pMemoryMap->endian == ENDIAN_BIG);
            quint32 nCmd = read_uint32(nOffset + offsetof(XMACH_DEF::load_command, cmd), bIsBigEndian);

            _appendTypedLoadCommand(listResult, xfStruct, nOffset, nCmd, xfStruct.sParent, pPdStruct);
        }
    } else if ((nStructID == STRUCTID_nlist) || (nStructID == STRUCTID_nlist_64)) {
        bool bIs64 = (nStructID == STRUCTID_nlist_64);
        qint32 nSymbolSize = bIs64 ? (qint32)sizeof(XMACH_DEF::nlist_64) : (qint32)sizeof(XMACH_DEF::nlist);
        qint64 nOffset = locToOffset(xfStruct.pMemoryMap, xfStruct.xLoc);
        qint32 nRows = qMin(xfStruct.nCount, 0x10000);

        if ((nOffset != -1) && (nRows > 0)) {
            XFHEADER xfSymbolTable = {};
            xfSymbolTable.sParentTag = xfStruct.sParent;
            xfSymbolTable.fileType = xfStruct.fileType;
            xfSymbolTable.structID = static_cast<XBinary::STRUCTID>(nStructID);
            xfSymbolTable.xLoc = xfStruct.xLoc;
            xfSymbolTable.nSize = nSymbolSize;
            xfSymbolTable.xfType = XFTYPE_TABLE;
            xfSymbolTable.listFields = getXFRecords(xfStruct.fileType, nStructID, xfStruct.xLoc);

            for (qint32 i = 0; i < nRows; i++) {
                qint64 nRowOffset = nOffset + (qint64)i * nSymbolSize;

                if (!checkOffsetSize(nRowOffset, nSymbolSize)) {
                    break;
                }

                xfSymbolTable.listRowLocations.append(nRowOffset);
            }

            xfSymbolTable.sTag = xfHeaderToTag(xfSymbolTable, structIDToString(nStructID), xfSymbolTable.sParentTag);
            listResult.append(xfSymbolTable);
        }
    } else if (nStructID == STRUCTID_string_table) {
        // Reconstruct path for -S (each of these derives its own offsets).
        XFHEADER xfHeader = {};
        if (_makeStringTable(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    } else if (nStructID == STRUCTID_indirect_symbol) {
        XFHEADER xfHeader = {};
        if (_makeIndirectSymbolTable(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    } else if (nStructID == STRUCTID_function_starts) {
        XFHEADER xfHeader = {};
        if (_makeFunctionStarts(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    } else if (nStructID == STRUCTID_data_in_code) {
        XFHEADER xfHeader = {};
        if (_makeDataInCode(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    } else if (nStructID == STRUCTID_chained_fixups_header) {
        XFHEADER xfHeader = {};
        if (_makeChainedFixupsHeader(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    } else if (nStructID == STRUCTID_chained_import) {
        XFHEADER xfHeader = {};
        if (_makeChainedImports(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    } else if (nStructID == STRUCTID_export) {
        XFHEADER xfHeader = {};
        if (_makeExportTable(&xfHeader, xfStruct.fileType, xfStruct.sParent)) {
            listResult.append(xfHeader);
        }
    }

    return listResult;
}

QString XMACH::getMIMEString()
{
    return "application/x-mach-o";
}

XADDR XMACH::readOpcodes(quint32 nType, char *pData, XADDR nAddress, qint64 nSize, QList<XBinary::OPCODE> *pListOpcodes, OPCODE_STATUS *pOpcodeStatus)
{
    XADDR nResult = 0;

    if (xmachAreOpcodeArgumentsValid(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus)) {
        if (nType == OPCODE_TYPE_REBASE) {
            nResult = readOpcodesInterface_rebase(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus);
        } else if (nType == OPCODE_TYPE_BIND) {
            nResult = readOpcodesInterface_bind(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus, true);
        } else if (nType == OPCODE_TYPE_LAZY_BIND) {
            nResult = readOpcodesInterface_bind(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus, false);
        } else if (nType == OPCODE_TYPE_WEAK_BIND) {
            nResult = readOpcodesInterface_bind(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus, true);
        } else if (nType == OPCODE_TYPE_EXPORT) {
            nResult = readOpcodesInterface_export(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus);
        } else {
            *pOpcodeStatus = OPCODE_STATUS_END;
        }
    }

    return nResult;
}

XADDR XMACH::readOpcodesInterface_rebase(char *pData, XADDR nAddress, qint64 nSize, QList<XBinary::OPCODE> *pListOpcodes, OPCODE_STATUS *pOpcodeStatus)
{
    XADDR nResult = 0;

    if (xmachAreOpcodeArgumentsValid(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus)) {
        OPCODE opcodeMain = {};
        OPCODE opcodeUleb1 = {};
        OPCODE opcodeUleb2 = {};

        quint8 nByte = _read_uint8(pData);

        bool bSuccess = true;
        bool bUleb1 = false;
        bool bUleb2 = false;
        bool bImm = false;

        switch (nByte & XMACH_DEF::S_REBASE_OPCODE_MASK) {
            case XMACH_DEF::S_REBASE_OPCODE_DONE:
                if (nByte == XMACH_DEF::S_REBASE_OPCODE_DONE) {
                    opcodeMain.sName = QString("REBASE_OPCODE_DONE");
                    *pOpcodeStatus = OPCODE_STATUS_END;
                } else {
                    bSuccess = false;
                    *pOpcodeStatus = OPCODE_STATUS_END;
                }
                break;
            case XMACH_DEF::S_REBASE_OPCODE_SET_TYPE_IMM:
                opcodeMain.sName = QString("REBASE_OPCODE_SET_TYPE_IMM");
                bImm = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB:
                opcodeMain.sName = QString("REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB");
                bImm = true;
                bUleb1 = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_ADD_ADDR_ULEB:
                opcodeMain.sName = QString("REBASE_OPCODE_ADD_ADDR_ULEB");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_REBASE_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_ADD_ADDR_IMM_SCALED:
                opcodeMain.sName = QString("REBASE_OPCODE_ADD_ADDR_IMM_SCALED");
                bImm = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_IMM_TIMES:
                opcodeMain.sName = QString("REBASE_OPCODE_DO_REBASE_IMM_TIMES");
                bImm = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_ULEB_TIMES:
                opcodeMain.sName = QString("REBASE_OPCODE_DO_REBASE_ULEB_TIMES");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_REBASE_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB:
                opcodeMain.sName = QString("REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_REBASE_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB:
                opcodeMain.sName = QString("REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB");
                bUleb1 = true;
                bUleb2 = true;
                bSuccess = (nByte & XMACH_DEF::S_REBASE_IMMEDIATE_MASK) == 0;
                break;
            default:
                bSuccess = false;
                *pOpcodeStatus = OPCODE_STATUS_END;
                break;
        }

        opcodeMain.nAddress = nAddress;
        opcodeMain.nSize = 1;

        nSize--;
        pData++;
        nResult++;
        nAddress++;

        if (bImm) {
            opcodeMain.sName += QString("(%1)").arg(nByte & XMACH_DEF::S_REBASE_IMMEDIATE_MASK);
        }

        if (bUleb1 && bSuccess) {
            bSuccess = _read_opcode_uleb128(&opcodeUleb1, &pData, &nSize, &nAddress, &nResult, "ULEB128");
        }

        if (bUleb2 && bSuccess) {
            bSuccess = _read_opcode_uleb128(&opcodeUleb2, &pData, &nSize, &nAddress, &nResult, "ULEB128");
        }

        if (bSuccess) {
            pListOpcodes->append(opcodeMain);

            if (bUleb1) pListOpcodes->append(opcodeUleb1);
            if (bUleb2) pListOpcodes->append(opcodeUleb2);
        } else {
            *pOpcodeStatus = OPCODE_STATUS_END;
            nResult = 0;
        }
    }

    return nResult;
}

XADDR XMACH::readOpcodesInterface_bind(char *pData, XADDR nAddress, qint64 nSize, QList<XBinary::OPCODE> *pListOpcodes, OPCODE_STATUS *pOpcodeStatus, bool bNullEnd)
{
    XADDR nResult = 0;

    if (xmachAreOpcodeArgumentsValid(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus)) {
        OPCODE opcodeMain = {};
        OPCODE opcodeUleb1 = {};
        OPCODE opcodeUleb2 = {};
        OPCODE opcodeString = {};

        quint8 nByte = _read_uint8(pData);

        bool bSuccess = true;
        bool bUleb1 = false;
        bool bUleb2 = false;
        bool bString = false;
        bool bImm = false;

        switch (nByte & XMACH_DEF::S_BIND_OPCODE_MASK) {
            case XMACH_DEF::S_BIND_OPCODE_DONE:
                if (nByte == XMACH_DEF::S_BIND_OPCODE_DONE) {
                    opcodeMain.sName = QString("BIND_OPCODE_DONE");
                    *pOpcodeStatus = bNullEnd ? OPCODE_STATUS_END : OPCODE_STATUS_SUCCESS;
                } else {
                    bSuccess = false;
                    *pOpcodeStatus = OPCODE_STATUS_END;
                }
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_DYLIB_ORDINAL_IMM:
                opcodeMain.sName = QString("BIND_OPCODE_SET_DYLIB_ORDINAL_IMM");
                bImm = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB:
                opcodeMain.sName = QString("BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_DYLIB_SPECIAL_IMM:
                opcodeMain.sName = QString("BIND_OPCODE_SET_DYLIB_SPECIAL_IMM");
                bImm = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM:
                opcodeMain.sName = QString("BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM");
                bImm = true;
                bString = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_TYPE_IMM:
                opcodeMain.sName = QString("BIND_OPCODE_SET_TYPE_IMM");
                bImm = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_ADDEND_SLEB:
                opcodeMain.sName = QString("BIND_OPCODE_SET_ADDEND_SLEB");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB:
                opcodeMain.sName = QString("BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB");
                bImm = true;
                bUleb1 = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_ADD_ADDR_ULEB:
                opcodeMain.sName = QString("BIND_OPCODE_ADD_ADDR_ULEB");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND:
                opcodeMain.sName = QString("BIND_OPCODE_DO_BIND");
                bSuccess = (nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB:
                opcodeMain.sName = QString("BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB");
                bUleb1 = true;
                bSuccess = (nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED:
                opcodeMain.sName = QString("BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED");
                bImm = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB:
                opcodeMain.sName = QString("BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB");
                bUleb1 = true;
                bUleb2 = true;
                bSuccess = (nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == 0;
                break;
            case XMACH_DEF::S_BIND_OPCODE_THREADED:
                opcodeMain.sName = QString("BIND_OPCODE_THREADED");
                bImm = true;
                if ((nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) == XMACH_DEF::S_BIND_SUBOPCODE_THREADED_SET_BIND_ORDINAL_TABLE_SIZE_ULEB) {
                    bUleb1 = true;
                } else if ((nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK) != XMACH_DEF::S_BIND_SUBOPCODE_THREADED_APPLY) {
                    bSuccess = false;
                    *pOpcodeStatus = OPCODE_STATUS_END;
                }
                break;
            default:
                bSuccess = false;
                *pOpcodeStatus = OPCODE_STATUS_END;
                break;
        }

        opcodeMain.nAddress = nAddress;
        opcodeMain.nSize = 1;

        nSize--;
        pData++;
        nResult++;
        nAddress++;

        if (bImm) {
            opcodeMain.sName += QString("(%1)").arg(nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK);
        }

        if (bString && bSuccess) {
            bSuccess = _read_opcode_ansiString(&opcodeString, &pData, &nSize, &nAddress, &nResult, "String");
        }

        if (bUleb1 && bSuccess) {
            bSuccess = _read_opcode_uleb128(&opcodeUleb1, &pData, &nSize, &nAddress, &nResult, "ULEB128");
        }

        if (bUleb2 && bSuccess) {
            bSuccess = _read_opcode_uleb128(&opcodeUleb2, &pData, &nSize, &nAddress, &nResult, "ULEB128");
        }

        if (bSuccess) {
            pListOpcodes->append(opcodeMain);

            if (bString) pListOpcodes->append(opcodeString);
            if (bUleb1) pListOpcodes->append(opcodeUleb1);
            if (bUleb2) pListOpcodes->append(opcodeUleb2);
        } else {
            *pOpcodeStatus = OPCODE_STATUS_END;
            nResult = 0;
        }
    }

    return nResult;
}

XADDR XMACH::readOpcodesInterface_export(char *pData, XADDR nAddress, qint64 nSize, QList<XBinary::OPCODE> *pListOpcodes, OPCODE_STATUS *pOpcodeStatus)
{
    XADDR nResult = 0;

    if (xmachAreOpcodeArgumentsValid(pData, nAddress, nSize, pListOpcodes, pOpcodeStatus)) {
        bool bSuccess = false;

        OPCODE opcodeTerminalSize = {};
        OPCODE opcodeFlags = {};
        OPCODE opcodeSymbolOffset = {};
        OPCODE opcodeChildCount = {};
        QList<OPCODE> listChildren;

        bool bFlags = false;
        bool bSymbolOffset = false;

        PACKED_UINT uTerminalSize = _read_uleb128(pData, nSize);

        if (uTerminalSize.bIsValid && (uTerminalSize.nByteSize > 0) && (uTerminalSize.nValue < (quint64)nSize)) {
            bSuccess = _read_opcode_uleb128(&opcodeTerminalSize, &pData, &nSize, &nAddress, &nResult, "Terminal size");

            if (uTerminalSize.nValue > 0) {
                bFlags = true;
                bSymbolOffset = true;
            }
        }

        if (bFlags && bSuccess) {
            bSuccess = _read_opcode_uleb128(&opcodeFlags, &pData, &nSize, &nAddress, &nResult, "Flags");
        }

        if (bSymbolOffset && bSuccess) {
            bSuccess = _read_opcode_uleb128(&opcodeSymbolOffset, &pData, &nSize, &nAddress, &nResult, "Symbol offset");
        }

        PACKED_UINT uChildCount = {};

        if (bSuccess) {
            uChildCount = _read_uleb128(pData, nSize);
            bSuccess = _read_opcode_uleb128(&opcodeChildCount, &pData, &nSize, &nAddress, &nResult, "Child count");
        }

        for (quint64 i = 0; i < uChildCount.nValue; i++) {
            OPCODE opcodeLabel = {};
            OPCODE opcodeOffset = {};

            if (bSuccess) bSuccess = _read_opcode_ansiString(&opcodeLabel, &pData, &nSize, &nAddress, &nResult, "Node label");
            if (bSuccess) bSuccess = _read_opcode_uleb128(&opcodeOffset, &pData, &nSize, &nAddress, &nResult, "Node offset");

            if (bSuccess) {
                listChildren.append(opcodeLabel);
                listChildren.append(opcodeOffset);
            } else {
                break;
            }
        }

        if ((uTerminalSize.nValue == 0) && (uChildCount.nValue == 0)) {
            bSuccess = false;
        }

        if (bSuccess) {
            pListOpcodes->append(opcodeTerminalSize);
            if (bFlags) pListOpcodes->append(opcodeFlags);
            if (bSymbolOffset) pListOpcodes->append(opcodeSymbolOffset);
            pListOpcodes->append(opcodeChildCount);
            pListOpcodes->append(listChildren);
        } else {
            nResult = 0;
        }
    }

    return nResult;
}

// QList<XBinary::DATA_HEADER> XMACH::getDataHeaders(const DATA_HEADERS_OPTIONS &dataHeadersOptions, PDSTRUCT *pPdStruct)
// {
//     QList<XBinary::DATA_HEADER> listResult;

//     if (dataHeadersOptions.nID == STRUCTID_UNKNOWN) {
//         DATA_HEADERS_OPTIONS _dataHeadersOptions = dataHeadersOptions;
//         _dataHeadersOptions.bChildren = true;
//         _dataHeadersOptions.dsID_parent = _addDefaultHeaders(&listResult, pPdStruct);
//         _dataHeadersOptions.dhMode = XBinary::DHMODE_HEADER;
//         _dataHeadersOptions.fileType = dataHeadersOptions.pMemoryMap->fileType;

//         if (dataHeadersOptions.pMemoryMap->mode == MODE_64) {
//             _dataHeadersOptions.nID = STRUCTID_mach_header_64;
//         } else {
//             _dataHeadersOptions.nID = STRUCTID_mach_header;
//         }

//         listResult.append(getDataHeaders(_dataHeadersOptions, pPdStruct));
//     } else {
//         qint64 nStartOffset = locationToOffset(dataHeadersOptions.pMemoryMap, dataHeadersOptions.locType, dataHeadersOptions.nLocation);

//         if (nStartOffset != -1) {
//             if ((dataHeadersOptions.nID == STRUCTID_mach_header) || (dataHeadersOptions.nID == STRUCTID_mach_header_64)) {
//                 XBinary::DATA_HEADER dataHeader = _initDataHeader(dataHeadersOptions, XMACH::structIDToString(dataHeadersOptions.nID));

//                 if (dataHeadersOptions.nID == STRUCTID_mach_header) {
//                     dataHeader.nSize = sizeof(XMACH_DEF::mach_header);
//                     quint32 cputype = read_uint32(nStartOffset + offsetof(XMACH_DEF::mach_header, cputype));

//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header, magic), 4, "magic", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderMagicsS(), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header, cputype), 4, "cputype", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderCpuTypesS(), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header, cpusubtype), 4, "cpusubtype", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderCpuSubTypesS(cputype), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header, filetype), 4, "filetype", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderFileTypesS(), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(
//                         getDataRecord(offsetof(XMACH_DEF::mach_header, ncmds), 4, "ncmds", VT_UINT32, DRF_COUNT, dataHeadersOptions.pMemoryMap->endian));
//                     dataHeader.listRecords.append(
//                         getDataRecord(offsetof(XMACH_DEF::mach_header, sizeofcmds), 4, "sizeofcmds", VT_UINT32, DRF_SIZE, dataHeadersOptions.pMemoryMap->endian));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header, flags), 4, "flags", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderFlagsS(), VL_TYPE_FLAGS));
//                 } else if (dataHeadersOptions.nID == STRUCTID_mach_header_64) {
//                     dataHeader.nSize = sizeof(XMACH_DEF::mach_header_64);
//                     quint32 cputype = read_uint32(nStartOffset + offsetof(XMACH_DEF::mach_header_64, cputype));

//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header_64, magic), 4, "magic", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderMagicsS(), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header_64, cputype), 4, "cputype", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderCpuTypesS(), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header_64, cpusubtype), 4, "cpusubtype", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderCpuSubTypesS(cputype), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header_64, filetype), 4, "filetype", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderFileTypesS(), VL_TYPE_LIST));
//                     dataHeader.listRecords.append(
//                         getDataRecord(offsetof(XMACH_DEF::mach_header_64, ncmds), 4, "ncmds", VT_UINT32, DRF_COUNT, dataHeadersOptions.pMemoryMap->endian));
//                     dataHeader.listRecords.append(
//                         getDataRecord(offsetof(XMACH_DEF::mach_header_64, sizeofcmds), 4, "sizeofcmds", VT_UINT32, DRF_SIZE, dataHeadersOptions.pMemoryMap->endian));
//                     dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::mach_header_64, flags), 4, "flags", VT_UINT32, DRF_UNKNOWN,
//                                                                   dataHeadersOptions.pMemoryMap->endian, XMACH::getHeaderFlagsS(), VL_TYPE_FLAGS));
//                     dataHeader.listRecords.append(
//                         getDataRecord(offsetof(XMACH_DEF::mach_header_64, reserved), 4, "reserved", VT_UINT32, DRF_UNKNOWN, dataHeadersOptions.pMemoryMap->endian));
//                 }

//                 listResult.append(dataHeader);

//                 if (dataHeadersOptions.bChildren) {
//                     qint64 nCommandsOffset = 0;
//                     qint64 nCommandsSize = 0;
//                     qint32 nCommandCount = 0;

//                     if (dataHeadersOptions.nID == STRUCTID_mach_header) {
//                         nCommandsOffset = sizeof(XMACH_DEF::mach_header);

//                         XMACH_DEF::mach_header mh = _read_mach_header(nStartOffset);

//                         nCommandCount = mh.ncmds;
//                         nCommandsSize = mh.sizeofcmds;
//                     } else if (dataHeadersOptions.nID == STRUCTID_mach_header_64) {
//                         nCommandsOffset = sizeof(XMACH_DEF::mach_header_64);

//                         XMACH_DEF::mach_header_64 mh = _read_mach_header_64(nStartOffset);

//                         nCommandCount = mh.ncmds;
//                         nCommandsSize = mh.sizeofcmds;
//                     }

//                     if (nCommandsSize) {
//                         DATA_HEADERS_OPTIONS _dataHeadersOptions = dataHeadersOptions;
//                         _dataHeadersOptions.bChildren = true;
//                         _dataHeadersOptions.dsID_parent = dataHeader.dsID;
//                         _dataHeadersOptions.dhMode = XBinary::DHMODE_TABLE;
//                         _dataHeadersOptions.nID = STRUCTID_load_command;
//                         _dataHeadersOptions.nLocation = dataHeader.nLocation + nCommandsOffset;
//                         _dataHeadersOptions.locType = dataHeader.locType;
//                         _dataHeadersOptions.nCount = nCommandCount;
//                         _dataHeadersOptions.nSize = nCommandsSize;

//                         listResult.append(getDataHeaders(_dataHeadersOptions, pPdStruct));
//                     }
//                 }

//             } else if (dataHeadersOptions.nID == STRUCTID_load_command) {
//                 XBinary::DATA_HEADER dataHeader = _initDataHeader(dataHeadersOptions, XMACH::structIDToString(dataHeadersOptions.nID));

//                 dataHeader.nSize = sizeof(XMACH_DEF::load_command);

//                 dataHeader.listRecords.append(getDataRecordDV(offsetof(XMACH_DEF::load_command, cmd), 4, "cmd", VT_UINT32, DRF_UNKNOWN,
//                                                               dataHeadersOptions.pMemoryMap->endian, XMACH::getLoadCommandTypesS(), VL_TYPE_LIST));
//                 dataHeader.listRecords.append(
//                     getDataRecord(offsetof(XMACH_DEF::load_command, cmdsize), 4, "cmdsize", VT_UINT32, DRF_SIZE, dataHeadersOptions.pMemoryMap->endian));

//                 listResult.append(dataHeader);
//             }
//         }
//     }

//     return listResult;
// }

QList<QString> XMACH::getSearchSignatures()
{
    QList<QString> listResult;

    listResult.append("CEFAEDFE");
    listResult.append("CFFAEDFE");
    listResult.append("FEEDFACE");
    listResult.append("FEEDFACF");

    return listResult;
}

QString XMACH::_getFixedString(const char *pData, qint32 nMaxSize)
{
    qint32 nSize = 0;

    while ((nSize < nMaxSize) && (pData[nSize] != 0)) {
        nSize++;
    }

    return QString::fromUtf8(pData, nSize);
}

QByteArray XMACH::_readLinkeditBlob(qint64 nOffset, qint64 nSize, qint64 nLimit)
{
    QByteArray baResult;

    qint64 nFileSize = getSize();

    if ((nOffset >= 0) && (nSize > 0) && (nOffset < nFileSize)) {
        qint64 _nSize = qMin(nSize, nFileSize - nOffset);
        _nSize = qMin(_nSize, nLimit);

        baResult = read_array(nOffset, _nSize);
    }

    return baResult;
}

XMACH_DEF::entry_point_command XMACH::get_entry_point_command()
{
    XMACH_DEF::entry_point_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_MAIN, 0);

    if ((nOffset != -1) && checkOffsetSize(nOffset, sizeof(XMACH_DEF::entry_point_command))) {
        result = _read_entry_point_command(nOffset);
    }

    return result;
}

XMACH_DEF::build_version_command XMACH::get_build_version_command()
{
    XMACH_DEF::build_version_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_BUILD_VERSION, 0);

    if ((nOffset != -1) && checkOffsetSize(nOffset, sizeof(XMACH_DEF::build_version_command))) {
        result = _read_build_version_command(nOffset);
    }

    return result;
}

XMACH_DEF::twolevel_hints_command XMACH::get_twolevel_hints_command()
{
    XMACH_DEF::twolevel_hints_command result = {};

    qint64 nOffset = getCommandRecordOffset(XMACH_DEF::S_LC_TWOLEVEL_HINTS, 0);

    if ((nOffset != -1) && checkOffsetSize(nOffset, sizeof(XMACH_DEF::twolevel_hints_command))) {
        result = _read_twolevel_hints_command(nOffset);
    }

    return result;
}

XMACH_DEF::routines_command XMACH::_read_routines_command(qint64 nOffset)
{
    XMACH_DEF::routines_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, cmdsize), bIsBigEndian);
    result.init_address = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, init_address), bIsBigEndian);
    result.init_module = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, init_module), bIsBigEndian);
    result.reserved1 = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, reserved1), bIsBigEndian);
    result.reserved2 = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, reserved2), bIsBigEndian);
    result.reserved3 = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, reserved3), bIsBigEndian);
    result.reserved4 = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, reserved4), bIsBigEndian);
    result.reserved5 = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, reserved5), bIsBigEndian);
    result.reserved6 = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command, reserved6), bIsBigEndian);

    return result;
}

XMACH_DEF::routines_command_64 XMACH::_read_routines_command_64(qint64 nOffset)
{
    XMACH_DEF::routines_command_64 result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command_64, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::routines_command_64, cmdsize), bIsBigEndian);
    result.init_address = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, init_address), bIsBigEndian);
    result.init_module = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, init_module), bIsBigEndian);
    result.reserved1 = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, reserved1), bIsBigEndian);
    result.reserved2 = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, reserved2), bIsBigEndian);
    result.reserved3 = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, reserved3), bIsBigEndian);
    result.reserved4 = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, reserved4), bIsBigEndian);
    result.reserved5 = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, reserved5), bIsBigEndian);
    result.reserved6 = read_uint64(nOffset + offsetof(XMACH_DEF::routines_command_64, reserved6), bIsBigEndian);

    return result;
}

XMACH_DEF::prebound_dylib_command XMACH::_read_prebound_dylib_command(qint64 nOffset)
{
    XMACH_DEF::prebound_dylib_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::prebound_dylib_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::prebound_dylib_command, cmdsize), bIsBigEndian);
    result.name = read_uint32(nOffset + offsetof(XMACH_DEF::prebound_dylib_command, name), bIsBigEndian);
    result.nmodules = read_uint32(nOffset + offsetof(XMACH_DEF::prebound_dylib_command, nmodules), bIsBigEndian);
    result.linked_modules = read_uint32(nOffset + offsetof(XMACH_DEF::prebound_dylib_command, linked_modules), bIsBigEndian);

    return result;
}

XMACH_DEF::fileset_entry_command XMACH::_read_fileset_entry_command(qint64 nOffset)
{
    XMACH_DEF::fileset_entry_command result = {};

    bool bIsBigEndian = isBigEndian();

    result.cmd = read_uint32(nOffset + offsetof(XMACH_DEF::fileset_entry_command, cmd), bIsBigEndian);
    result.cmdsize = read_uint32(nOffset + offsetof(XMACH_DEF::fileset_entry_command, cmdsize), bIsBigEndian);
    result.vmaddr = read_uint64(nOffset + offsetof(XMACH_DEF::fileset_entry_command, vmaddr), bIsBigEndian);
    result.fileoff = read_uint64(nOffset + offsetof(XMACH_DEF::fileset_entry_command, fileoff), bIsBigEndian);
    result.entry_id = read_uint32(nOffset + offsetof(XMACH_DEF::fileset_entry_command, entry_id), bIsBigEndian);
    result.reserved = read_uint32(nOffset + offsetof(XMACH_DEF::fileset_entry_command, reserved), bIsBigEndian);

    return result;
}

XMACH_DEF::dyld_chained_starts_in_segment XMACH::_read_dyld_chained_starts_in_segment(qint64 nOffset)
{
    XMACH_DEF::dyld_chained_starts_in_segment result = {};

    bool bIsBigEndian = isBigEndian();

    // The packed on-disk layout is 22 bytes + page_start[]; the C struct is padded, so use fixed offsets.
    result.size = read_uint32(nOffset + 0, bIsBigEndian);
    result.page_size = read_uint16(nOffset + 4, bIsBigEndian);
    result.pointer_format = read_uint16(nOffset + 6, bIsBigEndian);
    result.segment_offset = read_uint64(nOffset + 8, bIsBigEndian);
    result.max_valid_pointer = read_uint32(nOffset + 16, bIsBigEndian);
    result.page_count = read_uint16(nOffset + 20, bIsBigEndian);
    result.page_start[0] = read_uint16(nOffset + 22, bIsBigEndian);

    return result;
}

QList<XMACH::VERSION_MIN_RECORD> XMACH::getVersionMinRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getVersionMinRecords(&listCommandRecords);
}

QList<XMACH::VERSION_MIN_RECORD> XMACH::getVersionMinRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<VERSION_MIN_RECORD> listResult;

    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if (((command.nId == XMACH_DEF::S_LC_VERSION_MIN_MACOSX) || (command.nId == XMACH_DEF::S_LC_VERSION_MIN_IPHONEOS) ||
             (command.nId == XMACH_DEF::S_LC_VERSION_MIN_TVOS) || (command.nId == XMACH_DEF::S_LC_VERSION_MIN_WATCHOS)) &&
            (command.nSize >= (qint64)sizeof(XMACH_DEF::version_min_command))) {
            VERSION_MIN_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.version_min = _read_version_min_command(command.nStructOffset);

            listResult.append(record);
        }
    }

    return listResult;
}

QList<XMACH::BUILD_VERSION_RECORD> XMACH::getBuildVersionRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getBuildVersionRecords(&listCommandRecords);
}

QList<XMACH::BUILD_VERSION_RECORD> XMACH::getBuildVersionRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<BUILD_VERSION_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();
    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if ((command.nId == XMACH_DEF::S_LC_BUILD_VERSION) && (command.nSize >= (qint64)sizeof(XMACH_DEF::build_version_command))) {
            BUILD_VERSION_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.build_version = _read_build_version_command(command.nStructOffset);

            qint64 nMaxTools = (command.nSize - (qint64)sizeof(XMACH_DEF::build_version_command)) / (qint64)sizeof(XMACH_DEF::build_tool_version);
            qint64 nNumberOfTools = qMin((qint64)record.build_version.ntools, nMaxTools);
            nNumberOfTools = qMin(nNumberOfTools, (qint64)0x1000);

            qint64 nToolOffset = command.nStructOffset + (qint64)sizeof(XMACH_DEF::build_version_command);

            for (qint64 j = 0; j < nNumberOfTools; j++) {
                record.listTools.append(_read_build_tool_version(nToolOffset, bIsBigEndian));
                nToolOffset += sizeof(XMACH_DEF::build_tool_version);
            }

            listResult.append(record);
        }
    }

    return listResult;
}

QList<XMACH::THREAD_RECORD> XMACH::getThreadRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getThreadRecords(&listCommandRecords);
}

QList<XMACH::THREAD_RECORD> XMACH::getThreadRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<THREAD_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();
    quint32 nCpuType = (quint32)getHeader_cputype();
    qint64 nFileSize = getSize();
    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if ((command.nId != XMACH_DEF::S_LC_THREAD) && (command.nId != XMACH_DEF::S_LC_UNIXTHREAD)) {
            continue;
        }

        qint64 nEnd = qMin(command.nStructOffset + command.nSize, nFileSize);
        qint64 nPos = command.nStructOffset + (qint64)sizeof(XMACH_DEF::load_command);

        for (qint32 j = 0; (j < 0x100) && ((nPos + (qint64)sizeof(XMACH_DEF::state_hdr_t)) <= nEnd); j++) {
            THREAD_RECORD record = {};
            record.nCommandOffset = command.nStructOffset;
            record.nCommand = command.nId;
            record.nStructOffset = nPos;
            record.flavor = read_uint32(nPos + offsetof(XMACH_DEF::state_hdr_t, flavor), bIsBigEndian);
            record.count = read_uint32(nPos + offsetof(XMACH_DEF::state_hdr_t, count), bIsBigEndian);
            record.nStateOffset = nPos + (qint64)sizeof(XMACH_DEF::state_hdr_t);

            qint64 nAvailable = nEnd - record.nStateOffset;
            qint64 nStateSize = (qint64)record.count * 4;
            bool bTruncated = (nStateSize > nAvailable);

            if (bTruncated) {
                nStateSize = (nAvailable / 4) * 4;
            }

            record.nStateSize = nStateSize;

            qint64 nNumberOfWords = qMin(nStateSize / 4, (qint64)0x400);

            for (qint64 k = 0; k < nNumberOfWords; k++) {
                record.listStateWords.append(read_uint32(record.nStateOffset + k * 4, bIsBigEndian));
            }

            qint64 nState = record.nStateOffset;
            quint32 nFlavor = record.flavor;

            if (((nCpuType == XMACH_DEF::S_CPU_TYPE_I386) || (nCpuType == XMACH_DEF::S_CPU_TYPE_X86_64)) && (nFlavor == XMACH_DEF::S_x86_THREAD_STATE) &&
                (nStateSize >= (qint64)sizeof(XMACH_DEF::x86_state_hdr_t))) {
                // x86_THREAD_STATE wraps one of the two states with its own header
                nFlavor = read_uint32(nState, bIsBigEndian);
                nState += sizeof(XMACH_DEF::x86_state_hdr_t);
                nStateSize -= sizeof(XMACH_DEF::x86_state_hdr_t);
            }

            qint64 nPCOffset = -1;
            qint32 nPCSize = 0;

            if ((nCpuType == XMACH_DEF::S_CPU_TYPE_I386) && (nFlavor == XMACH_DEF::S_x86_THREAD_STATE32)) {
                nPCOffset = offsetof(XMACH_DEF::x86_thread_state32_t, eip);
                nPCSize = 4;
            } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_X86_64) && (nFlavor == XMACH_DEF::S_x86_THREAD_STATE64)) {
                nPCOffset = offsetof(XMACH_DEF::x86_thread_state64_t, rip);
                nPCSize = 8;
            } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_ARM) && (nFlavor == XMACH_DEF::S_ARM_THREAD_STATE)) {
                nPCOffset = offsetof(XMACH_DEF::arm_thread_state32_t, pc);
                nPCSize = 4;
            } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_ARM64) && (nFlavor == XMACH_DEF::S_ARM_THREAD_STATE64)) {
                nPCOffset = offsetof(XMACH_DEF::arm_thread_state64_t, pc);
                nPCSize = 8;
            } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_POWERPC) && (nFlavor == XMACH_DEF::PPC_THREAD_STATE)) {
                nPCOffset = offsetof(XMACH_DEF::ppc_thread_state32_t, srr0);
                nPCSize = 4;
            } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_POWERPC64) && (nFlavor == XMACH_DEF::PPC_THREAD_STATE64)) {
                nPCOffset = offsetof(XMACH_DEF::ppc_thread_state64_t, srr0);
                nPCSize = 8;
            } else if ((nCpuType == XMACH_DEF::S_CPU_TYPE_MC680x0) && (nFlavor == XMACH_DEF::S_M68K_THREAD_STATE_REGS)) {
                nPCOffset = offsetof(XMACH_DEF::m68k_thread_state32_t, pc);
                nPCSize = 4;
            }

            if ((nPCOffset != -1) && ((nPCOffset + nPCSize) <= nStateSize)) {
                record.bIsEntryPointValid = true;

                if (nPCSize == 8) {
                    record.nEntryPoint = read_uint64(nState + nPCOffset, bIsBigEndian);
                } else {
                    record.nEntryPoint = read_uint32(nState + nPCOffset, bIsBigEndian);
                }
            }

            listResult.append(record);

            if (bTruncated) {
                break;
            }

            nPos = record.nStateOffset + record.nStateSize;
        }
    }

    return listResult;
}

QList<XMACH::ROUTINES_RECORD> XMACH::getRoutinesRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getRoutinesRecords(&listCommandRecords);
}

QList<XMACH::ROUTINES_RECORD> XMACH::getRoutinesRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<ROUTINES_RECORD> listResult;

    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if ((command.nId == XMACH_DEF::S_LC_ROUTINES) && (command.nSize >= (qint64)sizeof(XMACH_DEF::routines_command))) {
            XMACH_DEF::routines_command routines = _read_routines_command(command.nStructOffset);

            ROUTINES_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.bIs64 = false;
            record.routines.cmd = routines.cmd;
            record.routines.cmdsize = routines.cmdsize;
            record.routines.init_address = routines.init_address;
            record.routines.init_module = routines.init_module;
            record.routines.reserved1 = routines.reserved1;
            record.routines.reserved2 = routines.reserved2;
            record.routines.reserved3 = routines.reserved3;
            record.routines.reserved4 = routines.reserved4;
            record.routines.reserved5 = routines.reserved5;
            record.routines.reserved6 = routines.reserved6;

            listResult.append(record);
        } else if ((command.nId == XMACH_DEF::S_LC_ROUTINES_64) && (command.nSize >= (qint64)sizeof(XMACH_DEF::routines_command_64))) {
            ROUTINES_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.bIs64 = true;
            record.routines = _read_routines_command_64(command.nStructOffset);

            listResult.append(record);
        }
    }

    return listResult;
}

QList<XMACH::STRING_COMMAND_RECORD> XMACH::getStringCommandRecords(quint32 nCommandID)
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getStringCommandRecords(nCommandID, &listCommandRecords);
}

QList<XMACH::STRING_COMMAND_RECORD> XMACH::getStringCommandRecords(quint32 nCommandID, QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<STRING_COMMAND_RECORD> listResult;

    bool bIsBigEndian = isBigEndian();
    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if ((command.nId == nCommandID) && (command.nSize >= (qint64)(sizeof(XMACH_DEF::load_command) + sizeof(quint32)))) {
            STRING_COMMAND_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.nCommand = command.nId;
            record.nCommandSize = (quint32)command.nSize;
            record.nStringOffset = read_uint32(command.nStructOffset + sizeof(XMACH_DEF::load_command), bIsBigEndian);

            if ((record.nStringOffset >= (sizeof(XMACH_DEF::load_command) + sizeof(quint32))) && ((qint64)record.nStringOffset < command.nSize)) {
                record.sString = read_ansiString(command.nStructOffset + record.nStringOffset, command.nSize - record.nStringOffset);
            }

            listResult.append(record);
        }
    }

    return listResult;
}

QList<XMACH::PREBOUND_DYLIB_RECORD> XMACH::getPreboundDylibRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getPreboundDylibRecords(&listCommandRecords);
}

QList<XMACH::PREBOUND_DYLIB_RECORD> XMACH::getPreboundDylibRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<PREBOUND_DYLIB_RECORD> listResult;

    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if ((command.nId == XMACH_DEF::S_LC_PREBOUND_DYLIB) && (command.nSize >= (qint64)sizeof(XMACH_DEF::prebound_dylib_command))) {
            PREBOUND_DYLIB_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.prebound_dylib = _read_prebound_dylib_command(command.nStructOffset);

            if ((record.prebound_dylib.name >= sizeof(XMACH_DEF::prebound_dylib_command)) && ((qint64)record.prebound_dylib.name < command.nSize)) {
                record.sName = read_ansiString(command.nStructOffset + record.prebound_dylib.name, command.nSize - record.prebound_dylib.name);
            }

            if ((record.prebound_dylib.linked_modules >= sizeof(XMACH_DEF::prebound_dylib_command)) &&
                ((qint64)record.prebound_dylib.linked_modules < command.nSize)) {
                qint64 nVectorSize = ((qint64)record.prebound_dylib.nmodules + 7) / 8;
                nVectorSize = qMin(nVectorSize, command.nSize - (qint64)record.prebound_dylib.linked_modules);

                record.baLinkedModules = _readLinkeditBlob(command.nStructOffset + record.prebound_dylib.linked_modules, nVectorSize, 0x10000);
            }

            listResult.append(record);
        }
    }

    return listResult;
}

QList<XMACH::TWOLEVEL_HINT_RECORD> XMACH::getTwoLevelHintRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getTwoLevelHintRecords(&listCommandRecords);
}

QList<XMACH::TWOLEVEL_HINT_RECORD> XMACH::getTwoLevelHintRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<TWOLEVEL_HINT_RECORD> listResult;

    qint64 nCommandOffset = getCommandRecordOffset(XMACH_DEF::S_LC_TWOLEVEL_HINTS, 0, pListCommandRecords);

    if ((nCommandOffset != -1) && checkOffsetSize(nCommandOffset, sizeof(XMACH_DEF::twolevel_hints_command))) {
        XMACH_DEF::twolevel_hints_command hints = _read_twolevel_hints_command(nCommandOffset);
        bool bIsBigEndian = isBigEndian();
        qint64 nFileSize = getSize();
        qint64 nOffset = hints.offset;
        qint64 nNumberOfHints = 0;

        if (nOffset < nFileSize) {
            nNumberOfHints = qMin((qint64)hints.nhints, (nFileSize - nOffset) / (qint64)sizeof(quint32));
            nNumberOfHints = qMin(nNumberOfHints, (qint64)XMACH_MAX_RECORDS);
        }

        for (qint64 i = 0; i < nNumberOfHints; i++) {
            quint32 nValue = read_uint32(nOffset, bIsBigEndian);

            TWOLEVEL_HINT_RECORD record = {};
            record.nStructOffset = nOffset;

            // struct twolevel_hint { uint32_t isub_image:8, itoc:24; } follows the bit order of the file's byte order
            if (bIsBigEndian) {
                record.isub_image = nValue >> 24;
                record.itoc = nValue & 0xFFFFFF;
            } else {
                record.isub_image = nValue & 0xFF;
                record.itoc = nValue >> 8;
            }

            listResult.append(record);

            nOffset += sizeof(quint32);
        }
    }

    return listResult;
}

QList<XMACH::FILESET_ENTRY_RECORD> XMACH::getFilesetEntryRecords()
{
    QList<COMMAND_RECORD> listCommandRecords = getCommandRecords();

    return getFilesetEntryRecords(&listCommandRecords);
}

QList<XMACH::FILESET_ENTRY_RECORD> XMACH::getFilesetEntryRecords(QList<COMMAND_RECORD> *pListCommandRecords)
{
    QList<FILESET_ENTRY_RECORD> listResult;

    qint32 nNumberOfCommands = pListCommandRecords->count();

    for (qint32 i = 0; i < nNumberOfCommands; i++) {
        const COMMAND_RECORD &command = pListCommandRecords->at(i);

        if ((command.nId == XMACH_DEF::S_LC_FILESET_ENTRY) && (command.nSize >= (qint64)sizeof(XMACH_DEF::fileset_entry_command))) {
            FILESET_ENTRY_RECORD record = {};
            record.nStructOffset = command.nStructOffset;
            record.fileset_entry = _read_fileset_entry_command(command.nStructOffset);

            if ((record.fileset_entry.entry_id >= sizeof(XMACH_DEF::fileset_entry_command)) && ((qint64)record.fileset_entry.entry_id < command.nSize)) {
                record.sEntryId = read_ansiString(command.nStructOffset + record.fileset_entry.entry_id, command.nSize - record.fileset_entry.entry_id);
            }

            listResult.append(record);
        }
    }

    return listResult;
}

QList<XMACH::DYLD_REBASE_RECORD> XMACH::getDyldRebaseRecords(PDSTRUCT *pPdStruct)
{
    QList<DYLD_REBASE_RECORD> listResult;

    XMACH_DEF::dyld_info_command dyldInfo = get_dyld_info_command();

    if (dyldInfo.rebase_size) {
        QList<SEGMENT_RECORD> listSegmentRecords = getSegmentRecords();

        listResult = decodeDyldRebaseOpcodes(dyldInfo.rebase_off, dyldInfo.rebase_size, &listSegmentRecords, pPdStruct);
    }

    return listResult;
}

static quint64 _getSegmentVmSize(QList<XMACH::SEGMENT_RECORD> *pListSegmentRecords, qint32 nSegmentIndex)
{
    const XMACH::SEGMENT_RECORD &segment = pListSegmentRecords->at(nSegmentIndex);

    return segment.bIs64 ? segment.s.segment64.vmsize : (quint64)segment.s.segment32.vmsize;
}

QList<XMACH::DYLD_REBASE_RECORD> XMACH::decodeDyldRebaseOpcodes(qint64 nOffset, qint64 nSize, QList<SEGMENT_RECORD> *pListSegmentRecords, PDSTRUCT *pPdStruct)
{
    QList<DYLD_REBASE_RECORD> listResult;

    QByteArray baData = _readLinkeditBlob(nOffset, nSize, XMACH_MAX_BLOB_SIZE);
    qint64 nDataSize = baData.size();
    const char *pData = baData.constData();

    quint64 nPointerSize = is64() ? 8 : 4;
    qint32 nNumberOfSegments = pListSegmentRecords->count();

    quint32 nType = 0;
    qint32 nSegmentIndex = 0;
    quint64 nSegmentOffset = 0;
    qint64 nPos = 0;
    bool bStop = false;

    while ((!bStop) && (nPos < nDataSize) && (listResult.count() < XMACH_MAX_RECORDS) && isPdStructNotCanceled(pPdStruct)) {
        qint64 nOpcodeOffset = nOffset + nPos;
        quint8 nByte = (quint8)pData[nPos++];
        quint8 nImmediate = nByte & XMACH_DEF::S_REBASE_IMMEDIATE_MASK;
        quint64 nCount = 0;
        quint64 nSkip = 0;
        quint64 nValue = 0;

        switch (nByte & XMACH_DEF::S_REBASE_OPCODE_MASK) {
            case XMACH_DEF::S_REBASE_OPCODE_DONE: bStop = true; break;
            case XMACH_DEF::S_REBASE_OPCODE_SET_TYPE_IMM: nType = nImmediate; break;
            case XMACH_DEF::S_REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB:
                nSegmentIndex = nImmediate;
                if (!xmachReadUleb(baData, &nPos, &nSegmentOffset)) bStop = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_ADD_ADDR_ULEB:
                if (xmachReadUleb(baData, &nPos, &nValue)) nSegmentOffset += nValue;
                else bStop = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_ADD_ADDR_IMM_SCALED: nSegmentOffset += (quint64)nImmediate * nPointerSize; break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_IMM_TIMES: nCount = nImmediate; break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_ULEB_TIMES:
                if (!xmachReadUleb(baData, &nPos, &nCount)) bStop = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB:
                if (xmachReadUleb(baData, &nPos, &nSkip)) nCount = 1;
                else bStop = true;
                break;
            case XMACH_DEF::S_REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB:
                if (!xmachReadUleb(baData, &nPos, &nCount) || !xmachReadUleb(baData, &nPos, &nSkip)) bStop = true;
                break;
            default: bStop = true; break;
        }

        for (quint64 i = 0; (!bStop) && (i < nCount); i++) {
            if (listResult.count() >= XMACH_MAX_RECORDS) {
                break;
            }

            // dyld rejects an address outside its segment: stop there, so a damaged repeat count
            // or a skip cannot produce up to XMACH_MAX_RECORDS records past the segment
            if ((nSegmentIndex >= nNumberOfSegments) || (nSegmentOffset >= _getSegmentVmSize(pListSegmentRecords, nSegmentIndex))) {
                bStop = true;
                break;
            }

            DYLD_REBASE_RECORD record = {};
            record.nOpcodeOffset = nOpcodeOffset;
            record.nType = nType;
            record.nSegmentIndex = nSegmentIndex;
            record.nSegmentOffset = nSegmentOffset;
            record.nAddress = (XADDR)-1;

            if (nSegmentIndex < nNumberOfSegments) {
                const SEGMENT_RECORD &segment = pListSegmentRecords->at(nSegmentIndex);
                record.nAddress = (segment.bIs64 ? segment.s.segment64.vmaddr : segment.s.segment32.vmaddr) + nSegmentOffset;
            }

            listResult.append(record);

            nSegmentOffset += nSkip + nPointerSize;
        }
    }

    return listResult;
}

QList<XMACH::DYLD_BIND_RECORD> XMACH::getDyldBindRecords(quint32 nOpcodeType, PDSTRUCT *pPdStruct)
{
    QList<DYLD_BIND_RECORD> listResult;

    XMACH_DEF::dyld_info_command dyldInfo = get_dyld_info_command();

    qint64 nOffset = 0;
    qint64 nSize = 0;

    if (nOpcodeType == OPCODE_TYPE_BIND) {
        nOffset = dyldInfo.bind_off;
        nSize = dyldInfo.bind_size;
    } else if (nOpcodeType == OPCODE_TYPE_WEAK_BIND) {
        nOffset = dyldInfo.weak_bind_off;
        nSize = dyldInfo.weak_bind_size;
    } else if (nOpcodeType == OPCODE_TYPE_LAZY_BIND) {
        nOffset = dyldInfo.lazy_bind_off;
        nSize = dyldInfo.lazy_bind_size;
    }

    if (nSize) {
        QList<SEGMENT_RECORD> listSegmentRecords = getSegmentRecords();

        listResult = decodeDyldBindOpcodes(nOpcodeType, nOffset, nSize, &listSegmentRecords, pPdStruct);
    }

    return listResult;
}

QList<XMACH::DYLD_BIND_RECORD> XMACH::decodeDyldBindOpcodes(quint32 nOpcodeType, qint64 nOffset, qint64 nSize, QList<SEGMENT_RECORD> *pListSegmentRecords,
                                                            PDSTRUCT *pPdStruct)
{
    QList<DYLD_BIND_RECORD> listResult;

    QByteArray baData = _readLinkeditBlob(nOffset, nSize, XMACH_MAX_BLOB_SIZE);
    qint64 nDataSize = baData.size();
    const char *pData = baData.constData();

    quint64 nPointerSize = is64() ? 8 : 4;
    qint32 nNumberOfSegments = pListSegmentRecords->count();
    bool bLazy = (nOpcodeType == OPCODE_TYPE_LAZY_BIND);

    quint32 nType = bLazy ? XMACH_DEF::S_BIND_TYPE_POINTER : 0;
    qint32 nSegmentIndex = 0;
    quint64 nSegmentOffset = 0;
    qint64 nLibraryOrdinal = 0;
    QString sSymbol;
    quint32 nSymbolFlags = 0;
    qint64 nAddend = 0;
    qint64 nPos = 0;
    bool bStop = false;

    while ((!bStop) && (nPos < nDataSize) && (listResult.count() < XMACH_MAX_RECORDS) && isPdStructNotCanceled(pPdStruct)) {
        qint64 nOpcodeOffset = nOffset + nPos;
        quint8 nByte = (quint8)pData[nPos++];
        quint8 nImmediate = nByte & XMACH_DEF::S_BIND_IMMEDIATE_MASK;
        quint64 nCount = 0;
        quint64 nSkip = 0;
        quint64 nValue = 0;

        switch (nByte & XMACH_DEF::S_BIND_OPCODE_MASK) {
            case XMACH_DEF::S_BIND_OPCODE_DONE:
                // Lazy binding info is a sequence of independent entries, each ending with DONE.
                if (!bLazy) bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_DYLIB_ORDINAL_IMM: nLibraryOrdinal = nImmediate; break;
            case XMACH_DEF::S_BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB:
                if (xmachReadUleb(baData, &nPos, &nValue)) nLibraryOrdinal = (qint64)nValue;
                else bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_DYLIB_SPECIAL_IMM:
                // 0 = self, otherwise a negative special ordinal (sign-extended 4-bit immediate)
                nLibraryOrdinal = (nImmediate == 0) ? 0 : (qint64)(qint8)(XMACH_DEF::S_BIND_OPCODE_MASK | nImmediate);
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM:
                nSymbolFlags = nImmediate;
                if (!xmachReadCString(baData, &nPos, nDataSize, &sSymbol)) bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_TYPE_IMM: nType = nImmediate; break;
            case XMACH_DEF::S_BIND_OPCODE_SET_ADDEND_SLEB:
                if (!xmachReadSleb(baData, &nPos, &nAddend)) bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB:
                nSegmentIndex = nImmediate;
                if (!xmachReadUleb(baData, &nPos, &nSegmentOffset)) bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_ADD_ADDR_ULEB:
                if (xmachReadUleb(baData, &nPos, &nValue)) nSegmentOffset += nValue;
                else bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND: nCount = 1; break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB:
                if (xmachReadUleb(baData, &nPos, &nSkip)) nCount = 1;
                else bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED:
                nCount = 1;
                nSkip = (quint64)nImmediate * nPointerSize;
                break;
            case XMACH_DEF::S_BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB:
                if (!xmachReadUleb(baData, &nPos, &nCount) || !xmachReadUleb(baData, &nPos, &nSkip)) bStop = true;
                break;
            case XMACH_DEF::S_BIND_OPCODE_THREADED:
                // Threaded binds (arm64e before chained fixups): the ordinal table size is consumed,
                // the pointer chains themselves are not described by this stream.
                if (nImmediate == XMACH_DEF::S_BIND_SUBOPCODE_THREADED_SET_BIND_ORDINAL_TABLE_SIZE_ULEB) {
                    if (!xmachReadUleb(baData, &nPos, &nValue)) bStop = true;
                } else if (nImmediate != XMACH_DEF::S_BIND_SUBOPCODE_THREADED_APPLY) {
                    bStop = true;
                }
                break;
            default: bStop = true; break;
        }

        for (quint64 i = 0; (!bStop) && (i < nCount); i++) {
            if (listResult.count() >= XMACH_MAX_RECORDS) {
                break;
            }

            // dyld rejects an address outside its segment: stop there, so a damaged repeat count
            // or a skip cannot produce up to XMACH_MAX_RECORDS records past the segment
            if ((nSegmentIndex >= nNumberOfSegments) || (nSegmentOffset >= _getSegmentVmSize(pListSegmentRecords, nSegmentIndex))) {
                bStop = true;
                break;
            }

            DYLD_BIND_RECORD record = {};
            record.nOpcodeOffset = nOpcodeOffset;
            record.nOpcodeType = nOpcodeType;
            record.nType = nType;
            record.nSegmentIndex = nSegmentIndex;
            record.nSegmentOffset = nSegmentOffset;
            record.nAddress = (XADDR)-1;
            record.nLibraryOrdinal = nLibraryOrdinal;
            record.sSymbol = sSymbol;
            record.nSymbolFlags = nSymbolFlags;
            record.nAddend = nAddend;

            if (nSegmentIndex < nNumberOfSegments) {
                const SEGMENT_RECORD &segment = pListSegmentRecords->at(nSegmentIndex);
                record.nAddress = (segment.bIs64 ? segment.s.segment64.vmaddr : segment.s.segment32.vmaddr) + nSegmentOffset;
            }

            listResult.append(record);

            nSegmentOffset += nSkip + nPointerSize;
        }
    }

    return listResult;
}

XBinary::OFFSETSIZE XMACH::getExportTrieOffsetSize()
{
    OFFSETSIZE osResult = {};

    XMACH_DEF::linkedit_data_command exportsTrie = get_linkedit_data(XMACH_DEF::S_LC_DYLD_EXPORTS_TRIE);

    if (exportsTrie.datasize) {
        osResult.nOffset = exportsTrie.dataoff;
        osResult.nSize = exportsTrie.datasize;
    } else {
        XMACH_DEF::dyld_info_command dyldInfo = get_dyld_info_command();

        osResult.nOffset = dyldInfo.export_off;
        osResult.nSize = dyldInfo.export_size;
    }

    return osResult;
}

QList<XMACH::EXPORT_TRIE_RECORD> XMACH::getExportTrieRecords(PDSTRUCT *pPdStruct)
{
    OFFSETSIZE osExport = getExportTrieOffsetSize();

    return getExportTrieRecords(osExport.nOffset, osExport.nSize, pPdStruct);
}

QList<XMACH::EXPORT_TRIE_RECORD> XMACH::getExportTrieRecords(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct)
{
    QList<EXPORT_TRIE_RECORD> listResult;

    QByteArray baData = _readLinkeditBlob(nOffset, nSize, XMACH_MAX_BLOB_SIZE);

    if (baData.size()) {
        _getExportTrieRecords(baData, nOffset, 0, QString(), &listResult, pPdStruct);
    }

    return listResult;
}

void XMACH::_getExportTrieRecords(const QByteArray &baData, qint64 nDataOffset, qint64 nStartNode, const QString &sPrefix, QList<EXPORT_TRIE_RECORD> *pListRecords,
                                  PDSTRUCT *pPdStruct)
{
    // Iterative depth-first walk (children in stored order). Every node is visited once, so a
    // node offset that points back into the trie (a loop) or to a shared node ends that branch.
    qint64 nDataSize = baData.size();
    const char *pData = baData.constData();

    QList<qint64> listStackNodes;
    QList<QString> listStackNames;
    QSet<qint64> stVisited;

    listStackNodes.append(nStartNode);
    listStackNames.append(sPrefix);

    while ((!listStackNodes.isEmpty()) && (pListRecords->count() < XMACH_MAX_RECORDS) && isPdStructNotCanceled(pPdStruct)) {
        qint64 nNode = listStackNodes.takeLast();
        QString sName = listStackNames.takeLast();

        if ((nNode < 0) || (nNode >= nDataSize) || stVisited.contains(nNode)) {
            continue;
        }

        stVisited.insert(nNode);

        qint64 nPos = nNode;
        quint64 nTerminalSize = 0;

        if (!xmachReadUleb(baData, &nPos, &nTerminalSize)) {
            continue;
        }

        if (nTerminalSize > (quint64)(nDataSize - nPos)) {
            continue;
        }

        if (nTerminalSize) {
            qint64 nTerminalEnd = nPos + (qint64)nTerminalSize;
            qint64 nTerminalPos = nPos;

            EXPORT_TRIE_RECORD record = {};
            record.nNodeOffset = nDataOffset + nNode;
            record.sName = sName;

            bool bValid = xmachReadUleb(baData, &nTerminalPos, &(record.nFlags));

            if (bValid) {
                if (record.nFlags & XMACH_DEF::S_EXPORT_SYMBOL_FLAGS_REEXPORT) {
                    bValid = xmachReadUleb(baData, &nTerminalPos, &(record.nOther));

                    if (bValid) {
                        bValid = xmachReadCString(baData, &nTerminalPos, nTerminalEnd, &(record.sImportName));
                    }
                } else {
                    bValid = xmachReadUleb(baData, &nTerminalPos, &(record.nAddress));

                    if (bValid && (record.nFlags & XMACH_DEF::S_EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER)) {
                        bValid = xmachReadUleb(baData, &nTerminalPos, &(record.nOther));
                    }
                }
            }

            if (bValid && (nTerminalPos <= nTerminalEnd)) {
                pListRecords->append(record);
            }

            nPos = nTerminalEnd;
        }

        if (nPos >= nDataSize) {
            continue;
        }

        qint32 nChildCount = (quint8)pData[nPos++];

        QList<qint64> listChildNodes;
        QList<QString> listChildNames;

        for (qint32 i = 0; i < nChildCount; i++) {
            QString sLabel;
            quint64 nChildNode = 0;

            if (!xmachReadCString(baData, &nPos, nDataSize, &sLabel)) {
                break;
            }

            if (!xmachReadUleb(baData, &nPos, &nChildNode)) {
                break;
            }

            if ((nChildNode < (quint64)nDataSize) && ((sName.size() + sLabel.size()) <= 0x4000)) {
                listChildNodes.append((qint64)nChildNode);
                listChildNames.append(sName + sLabel);
            }
        }

        for (qint32 i = listChildNodes.count() - 1; i >= 0; i--) {
            listStackNodes.append(listChildNodes.at(i));
            listStackNames.append(listChildNames.at(i));
        }
    }
}

XMACH_DEF::dyld_chained_fixups_header XMACH::get_dyld_chained_fixups_header()
{
    XMACH_DEF::dyld_chained_fixups_header result = {};

    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS);

    if (led.datasize && checkOffsetSize(led.dataoff, sizeof(XMACH_DEF::dyld_chained_fixups_header))) {
        result = _read_dyld_chained_fixups_header(led.dataoff);
    }

    return result;
}

QList<XMACH::CHAINED_STARTS_RECORD> XMACH::getChainedStartsRecords(PDSTRUCT *pPdStruct)
{
    QList<CHAINED_STARTS_RECORD> listResult;

    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS);

    if ((led.datasize >= sizeof(XMACH_DEF::dyld_chained_fixups_header)) && checkOffsetSize(led.dataoff, sizeof(XMACH_DEF::dyld_chained_fixups_header))) {
        XMACH_DEF::dyld_chained_fixups_header header = _read_dyld_chained_fixups_header(led.dataoff);
        bool bIsBigEndian = isBigEndian();
        qint64 nBlobEnd = qMin((qint64)led.dataoff + (qint64)led.datasize, getSize());
        qint64 nStartsOffset = (qint64)led.dataoff + header.starts_offset;

        if ((header.starts_offset != 0) && ((nStartsOffset + 4) <= nBlobEnd)) {
            quint32 nSegCount = read_uint32(nStartsOffset, bIsBigEndian);
            qint64 nMaxSegCount = (nBlobEnd - nStartsOffset - 4) / 4;
            qint64 nNumberOfSegments = qMin((qint64)nSegCount, nMaxSegCount);
            nNumberOfSegments = qMin(nNumberOfSegments, (qint64)0x100);

            for (qint64 i = 0; (i < nNumberOfSegments) && isPdStructNotCanceled(pPdStruct); i++) {
                quint32 nSegInfoOffset = read_uint32(nStartsOffset + 4 + i * 4, bIsBigEndian);

                if (nSegInfoOffset == 0) {
                    continue;
                }

                qint64 nSegmentStartsOffset = nStartsOffset + nSegInfoOffset;

                if ((nSegmentStartsOffset + 22) > nBlobEnd) {
                    continue;
                }

                CHAINED_STARTS_RECORD record = {};
                record.nStructOffset = nSegmentStartsOffset;
                record.nSegmentIndex = (qint32)i;
                record.starts = _read_dyld_chained_starts_in_segment(nSegmentStartsOffset);
                record.starts.page_start[0] = 0;

                qint64 nNumberOfPages = qMin((qint64)record.starts.page_count, (nBlobEnd - (nSegmentStartsOffset + 22)) / 2);

                for (qint64 j = 0; j < nNumberOfPages; j++) {
                    record.listPageStarts.append(read_uint16(nSegmentStartsOffset + 22 + j * 2, bIsBigEndian));
                }

                if (record.listPageStarts.count()) {
                    record.starts.page_start[0] = record.listPageStarts.at(0);
                }

                listResult.append(record);
            }
        }
    }

    return listResult;
}

QList<XMACH::CHAINED_IMPORT_RECORD> XMACH::getChainedImportRecords(PDSTRUCT *pPdStruct)
{
    QList<CHAINED_IMPORT_RECORD> listResult;

    XMACH_DEF::linkedit_data_command led = get_linkedit_data(XMACH_DEF::S_LC_DYLD_CHAINED_FIXUPS);

    if ((led.datasize >= sizeof(XMACH_DEF::dyld_chained_fixups_header)) && checkOffsetSize(led.dataoff, sizeof(XMACH_DEF::dyld_chained_fixups_header))) {
        XMACH_DEF::dyld_chained_fixups_header header = _read_dyld_chained_fixups_header(led.dataoff);
        bool bIsBigEndian = isBigEndian();
        qint64 nBlobEnd = qMin((qint64)led.dataoff + (qint64)led.datasize, getSize());

        qint64 nEntrySize = 0;

        if (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT) {
            nEntrySize = 4;
        } else if (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT_ADDEND) {
            nEntrySize = 8;
        } else if (header.imports_format == XMACH_DEF::S_DYLD_CHAINED_IMPORT_ADDEND64) {
            nEntrySize = 16;
        }

        qint64 nImportsOffset = (qint64)led.dataoff + header.imports_offset;
        qint64 nSymbolsOffset = (qint64)led.dataoff + header.symbols_offset;

        if (nEntrySize && (nImportsOffset < nBlobEnd)) {
            qint64 nNumberOfImports = qMin((qint64)header.imports_count, (nBlobEnd - nImportsOffset) / nEntrySize);
            nNumberOfImports = qMin(nNumberOfImports, (qint64)XMACH_MAX_RECORDS);

            for (qint64 i = 0; (i < nNumberOfImports) && isPdStructNotCanceled(pPdStruct); i++) {
                qint64 nRowOffset = nImportsOffset + i * nEntrySize;

                CHAINED_IMPORT_RECORD record = {};
                record.nStructOffset = nRowOffset;
                record.nIndex = (qint32)i;

                if (nEntrySize == 16) {
                    quint64 nValue = read_uint64(nRowOffset, bIsBigEndian);
                    quint32 nOrdinal = (quint32)(nValue & 0xFFFF);

                    record.nLibraryOrdinal = (nOrdinal > 0xFFF0) ? (qint32)(qint16)nOrdinal : (qint32)nOrdinal;
                    record.bWeakImport = (nValue >> 16) & 1;
                    record.nNameOffset = (quint32)(nValue >> 32);
                    record.nAddend = (qint64)read_uint64(nRowOffset + 8, bIsBigEndian);
                } else {
                    quint32 nValue = read_uint32(nRowOffset, bIsBigEndian);
                    quint32 nOrdinal = nValue & 0xFF;

                    record.nLibraryOrdinal = (nOrdinal > 0xF0) ? (qint32)(qint8)nOrdinal : (qint32)nOrdinal;
                    record.bWeakImport = (nValue >> 8) & 1;
                    record.nNameOffset = nValue >> 9;

                    if (nEntrySize == 8) {
                        record.nAddend = read_int32(nRowOffset + 4, bIsBigEndian);
                    }
                }

                qint64 nNameOffset = nSymbolsOffset + record.nNameOffset;

                if ((header.symbols_format == 0) && (nNameOffset < nBlobEnd)) {
                    record.sName = read_ansiString(nNameOffset, qMin(nBlobEnd - nNameOffset, (qint64)0x1000));
                }

                listResult.append(record);
            }
        }
    }

    return listResult;
}

qint32 XMACH::getChainedPointerStride(quint16 nPointerFormat)
{
    qint32 nResult = 0;

    switch (nPointerFormat) {
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND24:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_SHARED_CACHE: nResult = 8; break;
        case XMACH_DEF::S_DYLD_CHAINED_PTR_64:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_64_OFFSET:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_32:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_32_CACHE:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_32_FIRMWARE:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_KERNEL:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_64_KERNEL_CACHE:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_FIRMWARE:
        case XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_SEGMENTED: nResult = 4; break;
        case XMACH_DEF::S_DYLD_CHAINED_PTR_X86_64_KERNEL_CACHE: nResult = 1; break;
    }

    return nResult;
}

QMap<quint64, QString> XMACH::getDyldChainedPointerFormats()
{
    QMap<quint64, QString> mapResult;

    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E, "DYLD_CHAINED_PTR_ARM64E");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_64, "DYLD_CHAINED_PTR_64");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_32, "DYLD_CHAINED_PTR_32");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_32_CACHE, "DYLD_CHAINED_PTR_32_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_32_FIRMWARE, "DYLD_CHAINED_PTR_32_FIRMWARE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_64_OFFSET, "DYLD_CHAINED_PTR_64_OFFSET");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_KERNEL, "DYLD_CHAINED_PTR_ARM64E_KERNEL");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_64_KERNEL_CACHE, "DYLD_CHAINED_PTR_64_KERNEL_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND, "DYLD_CHAINED_PTR_ARM64E_USERLAND");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_FIRMWARE, "DYLD_CHAINED_PTR_ARM64E_FIRMWARE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_X86_64_KERNEL_CACHE, "DYLD_CHAINED_PTR_X86_64_KERNEL_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND24, "DYLD_CHAINED_PTR_ARM64E_USERLAND24");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_SHARED_CACHE, "DYLD_CHAINED_PTR_ARM64E_SHARED_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_SEGMENTED, "DYLD_CHAINED_PTR_ARM64E_SEGMENTED");

    return mapResult;
}

QMap<quint64, QString> XMACH::getDyldChainedPointerFormatsS()
{
    QMap<quint64, QString> mapResult;

    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E, "ARM64E");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_64, "64");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_32, "32");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_32_CACHE, "32_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_32_FIRMWARE, "32_FIRMWARE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_64_OFFSET, "64_OFFSET");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_KERNEL, "ARM64E_KERNEL");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_64_KERNEL_CACHE, "64_KERNEL_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND, "ARM64E_USERLAND");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_FIRMWARE, "ARM64E_FIRMWARE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_X86_64_KERNEL_CACHE, "X86_64_KERNEL_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND24, "ARM64E_USERLAND24");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_SHARED_CACHE, "ARM64E_SHARED_CACHE");
    mapResult.insert(XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_SEGMENTED, "ARM64E_SEGMENTED");

    return mapResult;
}

QList<XMACH::CHAINED_FIXUP_RECORD> XMACH::getChainedFixupRecords(PDSTRUCT *pPdStruct)
{
    QList<CHAINED_FIXUP_RECORD> listResult;

    QList<CHAINED_STARTS_RECORD> listStarts = getChainedStartsRecords(pPdStruct);

    if (listStarts.isEmpty()) {
        return listResult;
    }

    QList<CHAINED_IMPORT_RECORD> listImports = getChainedImportRecords(pPdStruct);
    QList<SEGMENT_RECORD> listSegments = getSegmentRecords();

    bool bIsBigEndian = isBigEndian();
    qint64 nFileSize = getSize();
    qint32 nNumberOfImports = listImports.count();
    qint32 nNumberOfStarts = listStarts.count();

    for (qint32 i = 0; (i < nNumberOfStarts) && isPdStructNotCanceled(pPdStruct); i++) {
        const CHAINED_STARTS_RECORD &starts = listStarts.at(i);

        quint16 nFormat = starts.starts.pointer_format;
        qint64 nStride = getChainedPointerStride(nFormat);
        bool bIs32 = (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_32);
        bool bIsArm64e = (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E) || (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_KERNEL) ||
                         (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND) || (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_FIRMWARE) ||
                         (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND24);
        bool bIs64 = (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_64) || (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_64_OFFSET);
        bool bIsKernelCache = (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_64_KERNEL_CACHE) || (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_X86_64_KERNEL_CACHE);

        if ((!bIs32) && (!bIsArm64e) && (!bIs64) && (!bIsKernelCache)) {
            continue;  // pointer layout not decoded (32_CACHE, 32_FIRMWARE, ARM64E_SHARED_CACHE, ARM64E_SEGMENTED, unknown)
        }

        if ((starts.nSegmentIndex >= listSegments.count()) || (starts.starts.page_size == 0)) {
            continue;
        }

        const SEGMENT_RECORD &segment = listSegments.at(starts.nSegmentIndex);
        quint64 nSegmentFileOffset64 = segment.bIs64 ? segment.s.segment64.fileoff : (quint64)segment.s.segment32.fileoff;
        quint64 nSegmentFileSize64 = segment.bIs64 ? segment.s.segment64.filesize : (quint64)segment.s.segment32.filesize;

        // 64-bit fileoff/filesize are untrusted: the segment must start in the file, its end is clamped to the file
        if (nSegmentFileOffset64 >= (quint64)nFileSize) {
            continue;
        }

        qint64 nSegmentFileOffset = (qint64)nSegmentFileOffset64;
        qint64 nSegmentEnd = nFileSize;

        if (nSegmentFileSize64 < (quint64)(nFileSize - nSegmentFileOffset)) {
            nSegmentEnd = nSegmentFileOffset + (qint64)nSegmentFileSize64;
        }
        qint64 nPointerSize = bIs32 ? 4 : 8;
        qint64 nMaxChain = (starts.starts.page_size / nStride) + 1;

        qint32 nNumberOfPages = starts.listPageStarts.count();

        for (qint32 j = 0; (j < nNumberOfPages) && isPdStructNotCanceled(pPdStruct); j++) {
            quint16 nPageStart = starts.listPageStarts.at(j);

            if (nPageStart == XMACH_DEF::S_DYLD_CHAINED_PTR_START_NONE) {
                continue;
            }

            QList<quint16> listChainStarts;

            if (bIs32 && (nPageStart & XMACH_DEF::S_DYLD_CHAINED_PTR_START_MULTI)) {
                // page has several chains: the low bits index page_start[] (the extra starts follow the
                // page_count entries), the last start of the page has START_LAST
                qint64 nIndex = nPageStart & ~XMACH_DEF::S_DYLD_CHAINED_PTR_START_MULTI;
                qint64 nChainStartsOffset = starts.nStructOffset + 22 + nIndex * 2;

                for (qint32 k = 0; k < 0x100; k++) {
                    if (!checkOffsetSize(nChainStartsOffset + k * 2, 2)) {
                        break;
                    }

                    quint16 nChainStart = read_uint16(nChainStartsOffset + k * 2, bIsBigEndian);
                    listChainStarts.append(nChainStart & ~XMACH_DEF::S_DYLD_CHAINED_PTR_START_LAST);

                    if (nChainStart & XMACH_DEF::S_DYLD_CHAINED_PTR_START_LAST) {
                        break;
                    }
                }
            } else {
                listChainStarts.append(nPageStart);
            }

            qint32 nNumberOfChains = listChainStarts.count();

            for (qint32 k = 0; k < nNumberOfChains; k++) {
                qint64 nPointerOffset = nSegmentFileOffset + (qint64)j * starts.starts.page_size + listChainStarts.at(k);

                for (qint64 l = 0; l < nMaxChain; l++) {
                    if ((listResult.count() >= XMACH_MAX_RECORDS) || (nPointerOffset < nSegmentFileOffset) || ((nPointerOffset + nPointerSize) > nSegmentEnd)) {
                        break;
                    }

                    CHAINED_FIXUP_RECORD record = {};
                    record.nOffset = nPointerOffset;
                    record.nSegmentIndex = starts.nSegmentIndex;
                    record.nPageIndex = j;
                    record.nPointerFormat = nFormat;

                    quint64 nValue = bIs32 ? (quint64)read_uint32(nPointerOffset, bIsBigEndian) : read_uint64(nPointerOffset, bIsBigEndian);
                    record.nRawValue = nValue;

                    if (bIs32) {
                        record.bIsBind = (nValue >> 31) & 1;
                        record.nNext = (nValue >> 26) & 0x1F;

                        if (record.bIsBind) {
                            record.nOrdinal = nValue & 0xFFFFF;
                            record.nAddend = (nValue >> 20) & 0x3F;
                        } else {
                            record.nTarget = nValue & 0x3FFFFFF;
                        }
                    } else if (bIs64) {
                        record.bIsBind = (nValue >> 63) & 1;
                        record.nNext = (nValue >> 51) & 0xFFF;

                        if (record.bIsBind) {
                            record.nOrdinal = nValue & 0xFFFFFF;
                            record.nAddend = (nValue >> 24) & 0xFF;
                        } else {
                            record.nTarget = nValue & 0xFFFFFFFFFULL;
                            record.nHigh8 = (nValue >> 36) & 0xFF;
                        }
                    } else if (bIsKernelCache) {
                        record.bIsAuth = (nValue >> 63) & 1;
                        record.nNext = (nValue >> 51) & 0xFFF;
                        record.nTarget = nValue & 0x3FFFFFFF;
                        record.nHigh8 = (nValue >> 30) & 0x3;  // cacheLevel
                        record.nDiversity = (nValue >> 32) & 0xFFFF;
                        record.bAddrDiv = (nValue >> 48) & 1;
                        record.nKey = (nValue >> 49) & 0x3;
                    } else {
                        bool bBind24 = (nFormat == XMACH_DEF::S_DYLD_CHAINED_PTR_ARM64E_USERLAND24);

                        record.bIsAuth = (nValue >> 63) & 1;
                        record.bIsBind = (nValue >> 62) & 1;
                        record.nNext = (nValue >> 51) & 0x7FF;

                        if (record.bIsAuth) {
                            record.nDiversity = (nValue >> 32) & 0xFFFF;
                            record.bAddrDiv = (nValue >> 48) & 1;
                            record.nKey = (nValue >> 49) & 0x3;

                            if (record.bIsBind) {
                                record.nOrdinal = bBind24 ? (nValue & 0xFFFFFF) : (nValue & 0xFFFF);
                            } else {
                                record.nTarget = nValue & 0xFFFFFFFF;
                            }
                        } else {
                            if (record.bIsBind) {
                                record.nOrdinal = bBind24 ? (nValue & 0xFFFFFF) : (nValue & 0xFFFF);

                                quint64 nAddend19 = (nValue >> 32) & 0x7FFFF;

                                if (nAddend19 & 0x40000) {
                                    nAddend19 |= 0xFFFFFFFFFFF80000ULL;
                                }

                                record.nAddend = (qint64)nAddend19;
                            } else {
                                record.nTarget = nValue & 0x7FFFFFFFFFFULL;
                                record.nHigh8 = (nValue >> 43) & 0xFF;
                            }
                        }
                    }

                    if (record.bIsBind && (record.nOrdinal < (quint32)nNumberOfImports)) {
                        record.sSymbol = listImports.at(record.nOrdinal).sName;
                    }

                    listResult.append(record);

                    if (record.nNext == 0) {
                        break;
                    }

                    nPointerOffset += (qint64)record.nNext * nStride;
                }
            }
        }
    }

    return listResult;
}

QList<XMACH::FUNCTION_RECORD> XMACH::getFunctionRecords(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct)
{
    QList<FUNCTION_RECORD> listRecords;

    XBinary::_MEMORY_MAP memoryMap = getMemoryMap();

    qint64 nRawOffset = 0;
    qint64 nEnd = nOffset + nSize;

    if ((nOffset < 0) || (nSize <= 0)) {
        return listRecords;
    }

    for (qint64 nCurrentOffset = nOffset; (nCurrentOffset < nEnd) && (listRecords.count() < XMACH_MAX_RECORDS) && isPdStructNotCanceled(pPdStruct);) {
        PACKED_UINT uleb128 = read_uleb128(nCurrentOffset, nEnd - nCurrentOffset);

        // read_uleb128 gives nByteSize == 0 past the end of the file: stop instead of looping in place
        if ((!uleb128.bIsValid) || (uleb128.nByteSize <= 0)) {
            break;
        }

        if ((uleb128.nValue == 0) && (nCurrentOffset != nOffset)) {
            break;
        }

        nRawOffset += uleb128.nValue;

        FUNCTION_RECORD record = {};
        record.nValue = uleb128.nValue;
        record.nDataOffset = nCurrentOffset;
        record.nDataSize = uleb128.nByteSize;
        record.nFunctionOffset = nRawOffset;
        record.nFunctionAddress = offsetToAddress(&memoryMap, nRawOffset);

        listRecords.append(record);

        nCurrentOffset += uleb128.nByteSize;
    }

    return listRecords;
}

XBinary *XMACH::createInstance(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress)
{
    Q_UNUSED(bIsImage)
    Q_UNUSED(nModuleAddress)

    return new XMACH(pDevice);
}

bool XMACH::handleInternalInfo(PDSTRUCT *pPdStruct)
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

void *XMACH::getInternalInfo(PDSTRUCT *pPdStruct)
{
    const bool bHandled = handleInternalInfo(pPdStruct);
    if (!bHandled) return nullptr;

    return &m_internalInfo;
}

void XMACH::setInternalInfo(void *pInternalInfo)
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
