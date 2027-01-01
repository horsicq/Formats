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
#ifndef XBINARY_H
#define XBINARY_H

#include <QAtomicInteger>
#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDirIterator>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QMap>
#include <QMutex>
#include <QPair>
#include <QSet>
#include <QSharedPointer>
#include <QTemporaryFile>
#include <QTextStream>
#include <QTimeZone>
#include <QUuid>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtEndian>

#ifndef QT_VERSION_MAJOR
#define QT_VERSION_MAJOR ((QT_VERSION >> 16) & 0xff)
#endif
#ifndef QT_VERSION_MINOR
#define QT_VERSION_MINOR ((QT_VERSION >> 8) & 0xff)
#endif
#ifndef QT_VERSION_PATCH
#define QT_VERSION_PATCH (QT_VERSION & 0xff)
#endif

// Lightweight UTC zone for QDateTime.  QTimeZone::utc() reads like the same thing
// but is the *backend* IANA "UTC" zone: it gives timeSpec() == Qt::TimeZone, renders
// as "+00:00" instead of "Z", and heap-allocates a QTimeZonePrivate on every call.
// QTimeZone::UTC (the Initialization enumerator) arrived in Qt 6.5; before that the
// Qt::TimeSpec overload is both correct and non-deprecated.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#define X_UTC_TZ QTimeZone(QTimeZone::UTC)
#else
#define X_UTC_TZ Qt::UTC
#endif

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0)) || defined(QT_CORE5COMPAT_LIB)
#include <QTextCodec>  // Qt5 Compat
#endif
#if QT_VERSION < QT_VERSION_CHECK(5, 0, 0)
#include <QRegExp>
#else
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#endif
#ifdef QT_DEBUG
#include <QDebug>
#endif
#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
#include <QRandomGenerator>
#elif QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QRandomGenerator>
#endif

#ifdef QT_GUI_LIB
#include <QColor>
#endif

#include <math.h>

#include "subdevice.h"
#include "xbinary_def.h"
#include "xelf_def.h"
#include "xle_def.h"
#include "xmach_def.h"
#include "xmsdos_def.h"
#include "xne_def.h"
#include "xpe_def.h"

#ifdef USE_XSIMD
extern "C" {
#include "xsimd/src/xsimd.h"
}
#endif

// TODO mb Functions
#define S_ALIGN_DOWN32(value, align) (((quint32)value) & ~((quint32)align - 1))
#define S_ALIGN_UP32(value, align) ((((quint32)value) & ((quint32)align - 1)) ? (S_ALIGN_DOWN32((quint32)value, (quint32)align) + (quint32)align) : ((quint32)value))

#define S_ALIGN_DOWN64(value, align) (((quint64)value) & ~((quint64)align - 1))
#define S_ALIGN_UP64(value, align) ((((quint64)value) & ((quint64)align - 1)) ? (S_ALIGN_DOWN64((quint64)value, (quint64)align) + (quint64)align) : ((quint64)value))

#define S_ALIGN_DOWN(value, align) ((value) & ~(align - 1))
#define S_ALIGN_UP(value, align) (((value) & (align - 1)) ? S_ALIGN_DOWN(value, align) + align : value)

#define S_LOWORD(value) ((quint16)((quint32)(value) & 0xFFFF))
#define S_HIWORD(value) ((quint16)((quint32)(value) >> 16))
#define S_FULL_VERSION(value1, value2, value3) ((quint32)((((quint16)value1) << 16) | (((quint8)value2) << 8) | ((quint8)value3)))

typedef quint64 XADDR;
#define XADDR_MAX ((XADDR)0xFFFFFFFFFFFFFFFF)
// #define XADDR_ERROR (XADDR)-1

#ifdef Q_OS_MAC
#include <CoreFoundation/CoreFoundation.h>  // Check
#endif

class XBinary : public QObject {
    Q_OBJECT

    static const double D_ENTROPY_THRESHOLD;  // 6.5 TODO set get

public:
    struct PDSTRUCT;

    struct XCONVERT {
        quint32 nID;
        QString sSetString;
        QString sTransString;
    };

    static QString XCONVERT_idToTransString(quint32 nID, XBinary::XCONVERT *pRecords, qint32 nRecordsSize);
    static QString XCONVERT_idToSetString(quint32 nID, XBinary::XCONVERT *pRecords, qint32 nRecordsSize);
    static QString XCONVERT_idToFtString(quint32 nID, XBinary::XCONVERT *pRecords, qint32 nRecordsSize);
    static quint32 XCONVERT_ftStringToId(const QString &sString, XBinary::XCONVERT *pRecords, qint32 nRecordsSize);
    static QString XCONVERT_translate(const QString &sString, XBinary::XCONVERT *pRecords, qint32 nRecordsSize);

    struct XIDSTRING {
        quint64 nID;
        QString sString;
    };

    static QString XIDSTRING_idToString(quint64 nID, XBinary::XIDSTRING *pRecords, qint32 nRecordsSize);
    static quint64 XIDSTRING_ftStringToId(const QString &sString, XBinary::XIDSTRING *pRecords, qint32 nRecordsSize);

    static QMap<quint64, QString> XIDSTRING_createMap(XBinary::XIDSTRING *pRecords, qint32 nRecordsSize);
    static QMap<quint64, QString> XIDSTRING_createMapPrefix(XBinary::XIDSTRING *pRecords, qint32 nRecordsSize, const QString &sPrefix);

    enum LT {
        LT_UNKNOWN = 0,
        LT_OFFSET,
        LT_ADDRESS,
        LT_RELADDRESS,
    };

    struct XLOC {
        LT locType;
        XADDR nLocation;
    };

    enum STRUCTID {
        STRUCTID_UNKNOWN = 0,
        STRUCTID_NFDSCAN,
        STRUCTID_DIESCAN,
        STRUCTID_YARASCAN,
        STRUCTID_VIRUSTOTALSCAN,
        STRUCTID_VISUALIZATION,
        STRUCTID_HEX,
        STRUCTID_DISASM,
        STRUCTID_ARCHIVE,
        STRUCTID_HASH,
        STRUCTID_STRINGS,
        STRUCTID_SIGNATURES,
        STRUCTID_REGIONS,
        STRUCTID_MEMORYMAP,
        STRUCTID_SYMBOLS,
        STRUCTID_IMPORT,
        STRUCTID_EXPORT,
        STRUCTID_RESOURCES,
        STRUCTID_ENTROPY,
        STRUCTID_EXTRACTOR,
        STRUCTID_SEARCH,
        STRUCTID_OVERLAY,
        STRUCTID_INFO,
        STRUCTID_TOOLS,
        STRUCTID_DEMANGLE
    };

    struct DATASET {
        qint64 nOffset;
        XADDR nAddress;
        qint64 nSize;
        QString sName;
        quint32 nType;
        // Optional
        qint64 nStringTableOffset;
        qint64 nStringTableSize;
    };

    enum HANDLE_METHOD {
        HANDLE_METHOD_UNKNOWN = 0,
        HANDLE_METHOD_STORE,
        HANDLE_METHOD_FILE,  // TODO Check
        HANDLE_METHOD_DEFLATE,
        HANDLE_METHOD_DEFLATE64,
        HANDLE_METHOD_BZIP2,
        HANDLE_METHOD_LZMA,
        HANDLE_METHOD_LZMA2,
        HANDLE_METHOD_XZ,
        HANDLE_METHOD_LZW_PDF,
        HANDLE_METHOD_ASCII85,
        HANDLE_METHOD_PPMD7,
        HANDLE_METHOD_PPMD8,
        HANDLE_METHOD_LZH1,
        HANDLE_METHOD_LZH5,
        HANDLE_METHOD_LZH6,
        HANDLE_METHOD_LZH7,
        HANDLE_METHOD_RAR_15,
        HANDLE_METHOD_RAR_20,
        HANDLE_METHOD_RAR_29,
        HANDLE_METHOD_RAR_50,
        HANDLE_METHOD_RAR_70,
        HANDLE_METHOD_LZSS_SZDD,
        HANDLE_METHOD_IT214_8,
        HANDLE_METHOD_IT214_16,
        HANDLE_METHOD_IT215_8,
        HANDLE_METHOD_IT215_16,
        HANDLE_METHOD_IMPLODED_4KDICT_2TREES,
        HANDLE_METHOD_IMPLODED_4KDICT_3TREES,
        HANDLE_METHOD_IMPLODED_8KDICT_2TREES,
        HANDLE_METHOD_IMPLODED_8KDICT_3TREES,
        HANDLE_METHOD_SHRINK,
        HANDLE_METHOD_REDUCE_1,
        HANDLE_METHOD_REDUCE_2,
        HANDLE_METHOD_REDUCE_3,
        HANDLE_METHOD_REDUCE_4,
        HANDLE_METHOD_ZLIB,
        HANDLE_METHOD_ZIP_AES,
        HANDLE_METHOD_ZIP_AES128,
        HANDLE_METHOD_ZIP_AES192,
        HANDLE_METHOD_ZIP_AES256,
        HANDLE_METHOD_7Z_AES,
        HANDLE_METHOD_RAR5_AES,
        HANDLE_METHOD_ZIPCRYPTO,
        HANDLE_METHOD_STORE_CAB,
        HANDLE_METHOD_MSZIP_CAB,
        HANDLE_METHOD_LZX_CAB,
        HANDLE_METHOD_BCJ,
        HANDLE_METHOD_BCJ2,
        HANDLE_METHOD_ARM64_BCJ,  // ARM64 branch/call/jump filter
        HANDLE_METHOD_PDF_IMAGEDATA,
        HANDLE_METHOD_PDF_CCITTIMAGE,
        HANDLE_METHOD_PDF_PALETTE,
        HANDLE_METHOD_ANDROID_XML,
        HANDLE_METHOD_ZSTD,         // Zstandard compression (tar.zst, .zst)
        HANDLE_METHOD_LZIP,         // LZIP compression - LZMA variant (tar.lz, .lz)
        HANDLE_METHOD_LZOP,         // LZO compression (tar.lzo, .lzo)
        HANDLE_METHOD_COMPRESS,     // Compress (.Z) - LZW algorithm (tar.Z, .Z)
        HANDLE_METHOD_ARJ,          // ARJ compression methods 1-3 (Huffman + LZSS)
        HANDLE_METHOD_ARJ_FASTEST,  // ARJ compression method 4 (simple LZSS)
        HANDLE_METHOD_BROTLI,       // Brotli compression (.br)
        HANDLE_METHOD_ACE,          // ACE method 1: LZ77 + Huffman
        HANDLE_METHOD_ACE_DELTA,    // Reserved legacy value; ACE TECH.TYPE 2 is unsupported BLOCKED_1
        HANDLE_METHOD_DELTA,        // Delta filter (7z/XZ), property byte = distance - 1
        HANDLE_METHOD_ARM_BCJ,      // ARM (LE) branch filter
        HANDLE_METHOD_ARMT_BCJ,     // ARM Thumb (LE) branch filter
        HANDLE_METHOD_PPC_BCJ,      // PowerPC (BE) branch filter
        HANDLE_METHOD_SPARC_BCJ,    // SPARC branch filter
        HANDLE_METHOD_IA64_BCJ,     // IA64 branch filter
        HANDLE_METHOD_LZX,          // LZX (CAB/CHM/WIM)
        HANDLE_METHOD_XPRESS,       // MS XPRESS plain LZ77 (MS-XCA)
        HANDLE_METHOD_XPRESS_HUFF,  // MS XPRESS Huffman (MS-XCA)
        HANDLE_METHOD_KWAJ_XOR,     // KWAJ method 1: XOR 0xFF
        HANDLE_METHOD_KWAJ_LZSS,    // KWAJ method 2: SZDD LZSS
        HANDLE_METHOD_KWAJ_LZH,     // KWAJ method 3: LZSS + Huffman
        HANDLE_METHOD_ZOO_LZD,      // ZOO method 1: LZD (13-bit LZW)
        HANDLE_METHOD_ZOO_LZH,      // ZOO method 2: LZH (lh5-compatible)
        HANDLE_METHOD_ASCIIHEX,     // PDF /ASCIIHexDecode
        HANDLE_METHOD_RUNLENGTH,    // PDF /RunLengthDecode (PackBits-style)
        HANDLE_METHOD_LZ4,          // LZ4 frame/legacy stream
        // Logical record decoded by its owning archive object.  This is a
        // routing marker, not a raw compression codec.
        HANDLE_METHOD_ARCHIVE_STREAM,
        // Decoder-only methods. Keep new values at the end so persisted values
        // of existing methods do not change. The first three were imported
        // from the 7-Zip ZS capability set.
        HANDLE_METHOD_LZ5,
        HANDLE_METHOD_LIZARD,
        HANDLE_METHOD_LZH4,
        HANDLE_METHOD_KWAJ_MSZIP,  // KWAJ method 4: length-prefixed MSZIP blocks
        // SEA ARC. The run-length stage is part of the method, not a separate
        // layer: 3/4/6/7/8 apply it, 5/9 do not. Methods 6 and 7 require
        // distinct hash-table decoders because hash slots are the stored codes.
        HANDLE_METHOD_ARC_PACK,     // ARC method 3: run-length only
        HANDLE_METHOD_ARC_SQUEEZE,  // ARC method 4: Huffman + run-length
        // Original ARC hash-table LZW reconstructed from the format: method 5 without
        // run-length, method 6 with it. Method 7 uses the appended HASHNEW id.
        HANDLE_METHOD_ARC_CRUNCH_OLD,
        HANDLE_METHOD_ARC_CRUNCH,
        HANDLE_METHOD_ARC_CRUNCH_DYN,  // ARC method 8: dynamic-width LZW + run-length
        HANDLE_METHOD_ARC_SQUASH,      // ARC method 9: dynamic-width LZW, no run-length
        HANDLE_METHOD_QUANTUM_CAB,     // CAB compression type 2 (Quantum). Kept at the tail so persisted ids do not move.
        HANDLE_METHOD_COKTEL_LZ,       // Coktel Vision STK/ITK LZSS
        HANDLE_METHOD_WINZIP_JPEG,     // ZIP method 96: WinZip JPEG recompression
        HANDLE_METHOD_WAVPACK,         // ZIP method 97: WavPack audio
        HANDLE_METHOD_AMIGA_LZX,       // Historical Amiga LZX (not CAB/WIM LZX)
        HANDLE_METHOD_MI10,            // Amiga MI10 backward escape-byte LZ
        HANDLE_METHOD_COMPACT_PRO_RLE,
        HANDLE_METHOD_COMPACT_PRO_LZH,
        HANDLE_METHOD_DISKDOUBLER_ADN,
        HANDLE_METHOD_DISKDOUBLER_DDN,
        HANDLE_METHOD_DISKDOUBLER_COMPACT_PRO,
        HANDLE_METHOD_LPAK_LZSS,
        HANDLE_METHOD_CDI_2336,
        HANDLE_METHOD_CDI_MODE1_2352,
        HANDLE_METHOD_CDI_MODE2_2352,
        HANDLE_METHOD_WISE_DEFLATE,
        // East Point Software EPFS LZW. Appended so persisted method ids stay
        // stable; unlike textbook LZW, a dictionary reset keeps its bit width.
        HANDLE_METHOD_EPFS_LZW,
        // Distinctive Software's multi-pass Stunts/4D resource compressor.
        HANDLE_METHOD_STUNTS_DSI,
        HANDLE_METHOD_XOR_A9,
        // PKWARE Data Compression Library Implode stream (also called
        // TTCOMP).  Unlike ZIP method 6, this stream carries its literal and
        // dictionary selectors in the first two bytes and uses fixed trees.
        HANDLE_METHOD_PKWARE_DCL_IMPLODE,
        // EMT/LOADDSKF track records use F1,value,count RLE and carry a
        // fixed per-track descriptor prefix.
        HANDLE_METHOD_EMT_RLE,
        // GPF Systems' GPFPACK wrapper stores independent 8192-byte blocks
        // using an MSB-first, early-width-change LZW stream.
        HANDLE_METHOD_GPFPACK_LZW,
        // GEM-View PAX/LZF0 adaptive Huffman plus circular-window LZ.
        HANDLE_METHOD_PAX_LZF,
        // Eschalon Setup / EDI Install ARCV version-1 CHNK payload.  This is
        // the 287-symbol Yoshizaki adaptive Huffman/LZSS variant with an
        // explicit EOF symbol and a 4 KiB history window.
        HANDLE_METHOD_ARCV_LZHUF,
        // Stock Yoshizaki F=60 sub-variant (315 symbols: 256 literals,
        // EOF=256, 257..314 = match lengths 3..60) whose header checksum is a
        // JAMCRC over the decompressed member.
        HANDLE_METHOD_ARCV_LZHUF60,
        // Windows Installer VISE exchanges each adjacent byte pair in its
        // otherwise standard raw-Deflate streams.
        HANDLE_METHOD_VISE_DEFLATE,
        // IBM OS/2 PACK2/FTCOMP's fT19 block codec.
        HANDLE_METHOD_FTCOMP_FT19,
        // DOS Navigator 1.x raw-Deflate variant.  Dynamic blocks serialize
        // their HDIST, HCLEN, and HLIT counts in that nonstandard order.
        HANDLE_METHOD_DN_COMPRESSED,
        // FoxPro Distribution Kit FPAK/FPPF Implode stream, including joined
        // version-1 continuation volumes.
        HANDLE_METHOD_FPAK_COMPRESSED,
        // JASC's pre-InstallShield setup compressor.  Directory records are
        // fully parsed even though its arithmetic/LZ payload is proprietary.
        HANDLE_METHOD_JASC_COMPRESSED,
        HANDLE_METHOD_SSM_PICTOOLS,
        HANDLE_METHOD_IS_SKIN_XOR,
        HANDLE_METHOD_SPIS_RLE,
        // IBM SaveRam/SaveRam2 adaptive-compression stream.
        HANDLE_METHOD_FLS_LZ,
        // Pocket Soft RTPatch counted banner lines.
        HANDLE_METHOD_RTPATCH_TEXT,
        // Canonical RNC1/RNC2 member stream inside an RNCA multi-file
        // container. Verification remains mandatory in the Ancient backend.
        HANDLE_METHOD_RNC,
        // Pocket Soft's adaptive Huffman/LZSS whole-file stream. Binary-delta
        // records remain HANDLE_METHOD_UNKNOWN because they need source data.
        HANDLE_METHOD_RTPATCH,
        HANDLE_METHOD_SQZ1,
        HANDLE_METHOD_SQZ2,
        HANDLE_METHOD_SQZ3,
        HANDLE_METHOD_SQZ4,
        HANDLE_METHOD_PAK_CRUSHED,
        HANDLE_METHOD_PAK_DISTILLED,
        HANDLE_METHOD_SSM_PICTOOLS5,
        // Aldus gen1 payload: block table + per-block TIFF/PDF-style LZW. Whole-buffer decoder - add the name to the whole-buffer family list at
        // xdecompress.cpp:3141-3160 alongside HANDLE_METHOD_GPFPACK_LZW, then the dispatch else-if next to it at :3254. A single record maps to one (offset,size,method)
        // triple, so the block loop lives inside the decoder exactly as decGpfPack does.
        HANDLE_METHOD_ALDUS_LZW,
        // Aldus gen2 payload: block table + one complete PKWARE DCL implode stream per block (the decoder reuses XDclDecoder). Same whole-buffer family list + dispatch
        // site as HANDLE_METHOD_ALDUS_LZW.
        HANDLE_METHOD_ALDUS_PKZP,
        // Adobe gen3 payload: block table + per-block [LE16 CRC-16/ARC][u8 method][data], method 0 stored / method 1 LHA -lh5- (dicbit 13, np 14, pbit 4), 1-2 LHA
        // sub-blocks per container block. Same whole-buffer family list + dispatch site as HANDLE_METHOD_ALDUS_LZW.
        HANDLE_METHOD_ALDUS_LZSH,
        // Philip Gage Byte Pair Encoding (C/C++ Users Journal, Feb 1994) as used by the Park Place Productions "PAK" container. Written from the byte layout recovered
        // from the samples; no third-party code vendored, licence clean. Append at the tail of the HANDLE_METHOD enum (after HANDLE_METHOD_SSM_PICTOOLS5) so persisted
        // ids do not move. NOTE: besides the else-if body below, HANDLE_METHOD_BPE_GAGE must also be added to the method list in the guarding if-condition of that same
        // branch (xdecompress.cpp ~lines 3141-3161, the branch that materialises `packed`/`unpacked` QByteArrays), next to HANDLE_METHOD_RTPATCH. It requires
        // FPART_PROP_UNCOMPRESSEDSIZE to be defined, which XBTHPAK always publishes.
        HANDLE_METHOD_BPE_GAGE,
        // Eschalon Setup ARCV 2.00, scrambled writer variant: prefix-XOR delta filter (seed 0x56) over the packed member, then the ordinary narrow ARCV LZHUF stream.
        // Place next to HANDLE_METHOD_ARCV_LZHUF (xbinary.h:344). Must ALSO be added to the buffered-method list at xdecompress.cpp:3145-3162, alongside
        // HANDLE_METHOD_ARCV_LZHUF.
        HANDLE_METHOD_ARCV2_LZHUF_DELTA,
        // Eschalon Setup ARCV 2.00, stored member inside a scrambled archive: the prefix-XOR delta filter (seed 0x56) is the whole codec, length-preserving. Place next
        // to HANDLE_METHOD_ARCV_LZHUF (xbinary.h:344). Must ALSO be added to the buffered-method list at xdecompress.cpp:3145-3162.
        HANDLE_METHOD_ARCV_XOR_DELTA,
        // AMPK method 2: Okumura LZSS, N=4096, F=18, LSB-first flag byte per 8 tokens. NOT HANDLE_METHOD_LZSS_SZDD: that path starts the ring cursor at N-16 instead of
        // N-18 and fails silently (right byte count, wrong bytes). Place the dispatch inside the existing whole-buffer block that materialises `packed`/`unpacked`
        // (xdecompress.cpp ~3140-3520) and ALSO add `(compressMethod == XBinary::HANDLE_METHOD_AMPK_LZSS)` to the disjunction at the top of that block (~line 3140) or
        // the branch is never reached.
        HANDLE_METHOD_AMPK_LZSS,
        // AMPK method 1: Okumura LZARI (LZSS over an adaptive binary arithmetic coder), N=4096, F=60, THRESHOLD=2, N_CHAR=314, M=15. No existing HANDLE_METHOD decodes
        // it. The coder primes 17 bits, so it reads 1-2 bytes past the member's declared compressedSize; the decoder returns zero bits there by design. Same placement
        // rule as HANDLE_METHOD_AMPK_LZSS: add it to the block's disjunction as well as the else-if.
        HANDLE_METHOD_AMPK_LZARI,
        // Classic SysV/AIX `pack` Huffman stream in its HEADERLESS form (no 0x1F1E magic, no embedded raw size) - what BFF 0xEA6C members contain. NO NEW ALGORITHM: it
        // is decoded by the already-vendored XAncientPrivate::UnixPackDecoder, reached through XAncientDecoder::TYPE_UNIX_PACK, exactly as HANDLE_METHOD_RNC already
        // reaches XAncientDecoder today, so no new licence boundary. Two central edits: (1) append HANDLE_METHOD_UNIX_PACK at the END of the HANDLE_METHOD enum in
        // _mylibs/Formats/xbinary.h (after HANDLE_METHOD_SSM_PICTOOLS5) so persisted ids do not move; (2) in _mylibs/XArchive/xdecompress.cpp add HANDLE_METHOD_UNIX_PACK
        // to the `||` condition list of the buffered packed/unpacked block (the list around lines 3141-3161 that already carries HANDLE_METHOD_RNC) and add the else-if
        // arm below next to the HANDLE_METHOD_RNC arm (~line 3242). That block's preamble already enforces bUncompressedSizeDefined and buffer-size sanity. Proof this
        // decoder is the right one: I re-implemented its exact table construction independently and the four members of 99_yzpccqpjzspqkion_U471905.bff decode to md5
        // fcef242d.../3ceb5ed7.../272f2045.../87606c2c..., identical to the reference implementation's extraction; the plan's author separately compiled the real in-tree
        // decoder and ran it over all 786 compressed members of the family, ok=786 bad=0. Largest packed member in the corpus is 5,519,197 raw / 4,365,781 packed, well
        // inside XAncientDecoder::MAX_RAW_SIZE (128 MiB).
        HANDLE_METHOD_UNIX_PACK,
        // Add the enumerator in xbinary.h next to HANDLE_METHOD_MSZIP_CAB (line ~248). IMPORTANT - xdecompress.cpp needs TWO edits, not one: (1) add `(compressMethod ==
        // XBinary::HANDLE_METHOD_ASYMETRIX_BLOCKS) ||` to the whole-buffer method list that opens the `packed`/`unpacked` branch at lines ~3141-3161 (the same chain that
        // contains HANDLE_METHOD_PKWARE_DCL_IMPLODE at line 3151), otherwise the new arm is unreachable and every member falls through to "Unknown compression method";
        // (2) add the else-if arm below to that branch's dispatch chain, next to the HANDLE_METHOD_PKWARE_DCL_IMPLODE arm at line ~3269. No codec maths is being added:
        // the arm only walks the 6-byte {u16 method, u32 packedLength} block frames, and the PKWARE DCL explode inside XAsymetrixDecoder is a port of the existing
        // decPkwareDcl (xdecompress.cpp:1325), kept local only because that function is static in another TU. Also add Algos/xasymetrixdecoder.h and .cpp to xarchive.pri
        // and xarchive.cmake alongside xasymetrix.h/.cpp.
        HANDLE_METHOD_ASYMETRIX_BLOCKS,
        // PhysTechSoft BSA member codec: LHA -lh6- static Huffman (NC=510/CBIT=9, NT=19/TBIT=5, NP=16/PBIT=5, THRESHOLD=3, 32 KiB window) with a SOLID dictionary. The
        // bit reader and Huffman state restart byte-aligned per member, but the window carries the preceding members' plaintext, so this cannot be aliased onto the
        // existing HANDLE_METHOD_LZH6 (measured: a fresh window decodes only 355 of 853 members; the other 498 come out as garbage). XBSN supplies the required history
        // as FPART_PROP_COMPRESSPROPERTIES, which the dispatch already has in scope as baProperty. PLACEMENT: add HANDLE_METHOD_BSN_LH6 to the OUTER group condition of
        // the buffer-decoder arm in XDecompress::decompress (the big `else if ((compressMethod == XBinary::HANDLE_METHOD_COMPACT_PRO_RLE) || ...)` list, currently
        // ~xdecompress.cpp:3141) so that `packed` / `unpacked` are materialised, then add the inner else-if below alongside the other decoders (~xdecompress.cpp:3193+).
        // baProperty is a function-scope local declared at ~line 2770 and is in scope there; it is empty for the first member of an archive, which the decoder handles as
        // the non-solid case.
        HANDLE_METHOD_BSN_LH6,
        // // Unix compress (LZW) stream that carries only the flags byte - the 1F 9D         // magic is not stored in the container, so XCompressDecoder's entry point
        // // cannot be pointed at it.         HANDLE_METHOD_COMPRESS_RAW
        HANDLE_METHOD_COMPRESS_RAW,
        // Eschalon Setup ARCV 2.00 written by the *Trial Edition* of the authoring tool: the payload is the very same prefix-XOR delta filter plus narrow ARCV LZHUF as
        // HANDLE_METHOD_ARCV2_LZHUF_DELTA, only the filter seed is 0xab instead of the Release Edition's 0x56. Nothing in the container names the edition (SETUP.STX says
        // "OEM=Eschalon Trial Edition" -- but that string only becomes readable after the stream is already decoded), so XARCV2::probeScramble has to try the seeds and
        // let the stream decide. Appended at the tail of the enum so persisted ids do not move. Must ALSO be added to the buffered-method list at
        // xdecompress.cpp:3149-3183, alongside HANDLE_METHOD_ARCV2_LZHUF_DELTA.
        HANDLE_METHOD_ARCV2_LZHUF_DELTA_TRIAL,
        // Stored member inside a Trial-Edition-scrambled ARCV 2.00 archive: the 0xab-seeded prefix-XOR delta filter is the whole codec, length-preserving. Same placement
        // rule as HANDLE_METHOD_ARCV2_LZHUF_DELTA_TRIAL.
        HANDLE_METHOD_ARCV_XOR_DELTA_TRIAL,
        // bzip 0.21 ('BZ0') stream: RLE1 -> Burrows-Wheeler -> move-to-front -> Fenwick structured model -> Moffat/Neal/Witten adaptive arithmetic coding. NOT an alias
        // of HANDLE_METHOD_BZIP2: bzip2 replaced the arithmetic back end with Huffman, so the two entropy stages share no code, and this container has no block magic, no
        // cleartext CRC and no cleartext origPtr - everything after the 4-byte header is already inside the coder. Decoded by XBZIP1Decoder (Algos/xbzip1decoder.*),
        // which is a STREAMING decoder because the uncompressed size is not knowable before decoding; it is therefore dispatched next to HANDLE_METHOD_BZIP2 in
        // xdecompress.cpp and must NOT be added to the whole-buffer method list (that list requires bUncompressedSizeDefined).
        HANDLE_METHOD_BZIP1,
        // TODO check more methods
        // ARC3 extensions: append to preserve persisted identifiers.
        HANDLE_METHOD_LHA_LEGACY,
        HANDLE_METHOD_DISKDOUBLER_LZW,
        HANDLE_METHOD_ARC_CRUNCH_HASHNEW,  // ARC 7: multiplicative hash LZW + RLE90.
        HANDLE_METHOD_ARC_COMPRESSED,      // ARC 0x7f: flag-prefixed Unix compress.
        // ARC4 corpus wave 1 codecs.
        HANDLE_METHOD_NETWARE_PACK2,
        HANDLE_METHOD_MATHCAD,
        HANDLE_METHOD_PCOMM_OS2,
        HANDLE_METHOD_KOLIBRI_KPACK,
        HANDLE_METHOD_INFOGRAMES_PAK,
        HANDLE_METHOD_SOLARIS_BOOT,
        HANDLE_METHOD_MWAVE_Z,
        // ARC4 corpus wave 2 codecs.
        HANDLE_METHOD_NPACK,
        HANDLE_METHOD_LZPIS2,
        // ARC4 corpus wave 3 codecs.
        // Eschalon Setup ARCV 4.00, member method 2: adaptive Huffman over a
        // 3245-symbol alphabet driving LZ77 with a 32 KiB window, LSB-first bit
        // packing. Shares nothing with HANDLE_METHOD_ARCV_LZHUF but the family name.
        HANDLE_METHOD_ARCV4_M2,
        HANDLE_METHOD_SILMARILS,
        // ARC4 corpus wave 4 codecs (unused ones are stripped after registration).
        HANDLE_METHOD_IS11,
        HANDLE_METHOD_EA,
        HANDLE_METHOD_SOFTPAQ_2,
        HANDLE_METHOD_GKSETUP,
        HANDLE_METHOD_EALIB,
        HANDLE_METHOD_MVA,
        HANDLE_METHOD_HFE,
        HANDLE_METHOD_SW,
        HANDLE_METHOD_SWAG,
        HANDLE_METHOD_QNX_BASE,
        HANDLE_METHOD_FLD,
        HANDLE_METHOD_MEGATECH_VOL,
        HANDLE_METHOD_QUANTUM,
        HANDLE_METHOD_HUFF,
        HANDLE_METHOD_JGPAK,
        HANDLE_METHOD_LZDIET,
        HANDLE_METHOD_RECOGNITA,
        HANDLE_METHOD_SLS,
        HANDLE_METHOD_MARC,
        HANDLE_METHOD_OPC,
        HANDLE_METHOD_NID,
        HANDLE_METHOD_PKT,
        HANDLE_METHOD_RSVK,
        HANDLE_METHOD_SAF,
        HANDLE_METHOD_STYLUS,
        HANDLE_METHOD_GAMOS,
        HANDLE_METHOD_GLU,
        HANDLE_METHOD_IGF1,
        HANDLE_METHOD_IRIX_SA,
        HANDLE_METHOD_LZHCXP,
        HANDLE_METHOD_PACKIT,
        HANDLE_METHOD_QUALITAS,
        HANDLE_METHOD_INTEDU_FT,
        HANDLE_METHOD_PC_SECURE,
        HANDLE_METHOD_STORK,
        HANDLE_METHOD_GOB2,
        HANDLE_METHOD_HAP,
        HANDLE_METHOD_HDCOPY,
        HANDLE_METHOD_HZL,
        HANDLE_METHOD_IGF2,
        HANDLE_METHOD_SETTLERS_FT,
        HANDLE_METHOD_SOS,
        HANDLE_METHOD_JAM,
        HANDLE_METHOD_JETBBS,
        HANDLE_METHOD_JM93,
        HANDLE_METHOD_KRML,
        HANDLE_METHOD_LOFI,
        HANDLE_METHOD_LZV1,
        HANDLE_METHOD_PAPERPORT,
        HANDLE_METHOD_PM_DISKCOPY,
        HANDLE_METHOD_SEA_DATA,
        HANDLE_METHOD_SQ,
        HANDLE_METHOD_EXE_EBOOKCREATOR,
        HANDLE_METHOD_IVT,
        HANDLE_METHOD_JBF,
        HANDLE_METHOD_RCF,
        HANDLE_METHOD_RIVERSOFT,
        HANDLE_METHOD_EXE_SBOOKBUILDER,
        HANDLE_METHOD_FMC1,
        HANDLE_METHOD_MAKESELF,
        HANDLE_METHOD_NEXTSTEP_DISKIMAGE,
        HANDLE_METHOD_QIP1,
        HANDLE_METHOD_SCI,
        HANDLE_METHOD_IS7_INX,
        HANDLE_METHOD_RAW_LZW15V,
        HANDLE_METHOD_GTU,
        HANDLE_METHOD_NOTETAB,
        HANDLE_METHOD_IZPACK,
        HANDLE_METHOD_RID,
        HANDLE_METHOD_ROMPAQ,
        HANDLE_METHOD_GAS_HUFF,
        HANDLE_METHOD_IRWINPAC,
        HANDLE_METHOD_COREL_LTEC,
        HANDLE_METHOD_EA_REFPACK,
        HANDLE_METHOD_NETWARE_PACK,
        // ARC5 corpus wave 1 codecs.
        HANDLE_METHOD_CLAY_LZ,
        HANDLE_METHOD_ARCFS_PACKED,
        HANDLE_METHOD_ARCFS_CRUNCHED,
        HANDLE_METHOD_ARCFS_COMPRESSED,
        HANDLE_METHOD_CMP_LZW,
        HANDLE_METHOD_CMP_LZSS,
        // ARC5 corpus wave 2 codecs.
        HANDLE_METHOD_SCL_SECTORS,
        HANDLE_METHOD_COPYQM_RLE,
        HANDLE_METHOD_KBOOM_LZW,
        // ARC5 corpus wave 3 codecs.
        HANDLE_METHOD_APRICOT_RLE,
        HANDLE_METHOD_CISO_BLOCKS,
        HANDLE_METHOD_CLOOP_BLOCKS,
        HANDLE_METHOD_CHIEFLZ,
        HANDLE_METHOD_HA_HSC,
        HANDLE_METHOD_HA_ASC,
        HANDLE_METHOD_LIM,
        HANDLE_METHOD_AIN,
        HANDLE_METHOD_DEOBFUSCATE,
        HANDLE_METHOD_ULEAD,
        HANDLE_METHOD_TOPSPEED,
        HANDLE_METHOD_PAKLEO,
        HANDLE_METHOD_TPS,
        HANDLE_METHOD_ZXZIP,
        HANDLE_METHOD_IMP,
        HANDLE_METHOD_SFPACK,
        HANDLE_METHOD_SQX,
        HANDLE_METHOD_VMARC,
        HANDLE_METHOD_TERSE,
        HANDLE_METHOD_VMDK,
        HANDLE_METHOD_SQUASHFS,
        HANDLE_METHOD_TARX2,
        HANDLE_METHOD_PANORAMA,
        HANDLE_METHOD_VMSSAVESET,
        HANDLE_METHOD_ZIE,
        HANDLE_METHOD_TELEDISK,
        HANDLE_METHOD_SZ_LZSS,
        HANDLE_METHOD_QDA,
        HANDLE_METHOD_C64WRAPTOR,
        HANDLE_METHOD_VMSDATABASE,
        HANDLE_METHOD_TARX1,
        HANDLE_METHOD_VMSPCSI,
        HANDLE_METHOD_TI99ARC,
        HANDLE_METHOD_XEDITPACK,
        HANDLE_METHOD_ZOOM,
        HANDLE_METHOD_ZCMP_BLOCKS,
        HANDLE_METHOD_WINTERSOFT_AHUFF,
        HANDLE_METHOD_WINTERSOFT_LZW15V,
        HANDLE_METHOD_ZPAK_DCL,
        HANDLE_METHOD_ZPAK_LZW,
        HANDLE_METHOD_ZTC,
        HANDLE_METHOD_TIVOLI,
        HANDLE_METHOD_WPK_B,
        HANDLE_METHOD_WPK_A,
        // 'XPAK' container payload. Declared with NO decoder on purpose: the
        // container is understood but its bit-oriented codec is not, and a
        // record left without a method would be read as HANDLE_METHOD_STORE
        // and hand back the compressed bytes as if they were the file.
        HANDLE_METHOD_XPAK,
        // Humongous Entertainment TLKB obfuscation: a constant 0x69 XOR over
        // the whole member, length-preserving. Named rather than left at STORE
        // so the record cannot publish obfuscated bytes as the file.
        HANDLE_METHOD_XOR_69,
        // Gentee installer member codec: LZ77 over a 0x8000 window driven by three
        // ADAPTIVE Huffman trees whose state runs continuously across the members,
        // so a member is produced only by replaying the members in front of it.
        // XGentee publishes the member index as FPART_PROP_COMPRESSPROPERTIES and
        // XGenteeDecoder does that replay itself, which is why the record must NOT
        // publish FPART_PROP_ISSOLID - that property selects the 7z folder path,
        // which needs FPART_PROP_STREAMUNPACKEDSIZE or FPART_PROP_SOLIDFOLDERINDEX
        // and refuses the record without them.  Besides decGenteeWholeBuffer(), it
        // must also be added to the whole-buffer method list that materialises
        // packed/unpacked in XDecompress::decompress.
        HANDLE_METHOD_GENTEE,
        // InstallShield ISSetupStream member: a nibble-swap-plus-XOR stream
        // filter keyed by the member's OWN name, with an optional zlib stream
        // underneath it.  XISSetupStream publishes the cipher selector, the
        // storage flag and the plain UTF-8 name as FPART_PROP_COMPRESSPROPERTIES;
        // the four-byte key salt lives ONLY in decISSetupStream() in
        // XArchive/core/xdecompress.cpp.  It must NOT join the whole-buffer
        // decoder group in XDecompress::decompress: the container records no
        // inflated length and that group requires one.
        HANDLE_METHOD_ISSETUPSTREAM,
        // CreateInstall "instcrin" member codec: LZ77 over an adaptive Huffman coder, 629 symbols (256 = end of stream, 257..628 a combined length/distance-slot pair,
        // length = (sym-257)%62+3, slot = (sym-257)/62), distance extra bits {4,6,8,10,12,14} over bases {0,16,80,336,1360,5456} plus the length, 32 KiB window restarted
        // per stream, MSB-first bits, no header. A member over 4,000,000 bytes is a chain of such streams, so `packed` is the member's whole stream extent. Decoded by
        // XCreateInstallDecoder::decode(). NOTE: besides the helper decCreateInstallWholeBuffer() it must also be added to the whole-buffer method list in the guarding
        // if-condition of that same branch in XDecompress::decompress (the branch that materialises `packed`/`unpacked`), next to HANDLE_METHOD_GENTEE. It requires
        // FPART_PROP_UNCOMPRESSEDSIZE, which XCreateInstallSFX always publishes. Append at the tail of the HANDLE_METHOD enum (after HANDLE_METHOD_ISSETUPSTREAM) so
        // persisted ids do not move.
        HANDLE_METHOD_CREATEINSTALL,
        // SBX (SpinnerBaker eXtractor) member codec: plain Yoshizaki LZHUF - LZSS over an adaptive Huffman tree - with no framing and no method field; dist variant 1, F
        // = 0x3c, THRESHOLD = 2, no end symbol, MAX_FREQ 0x8000, 0x2000-byte ring prefilled with 0x20, i.e. XLZHUFDecoder::getOptions(1, 1, 0, false, false, false) - the
        // same parameter set HANDLE_METHOD_ZTC uses, so this needs a dispatch and not a decoder. Appended at the tail of the enum so persisted ids do not move. Must ALSO
        // be added to the buffered-decoder method group in XDecompress::decompress (xdecompress.cpp, next to HANDLE_METHOD_ZTC); it requires FPART_PROP_UNCOMPRESSEDSIZE,
        // which XSBX always publishes.
        HANDLE_METHOD_SBX_LZHUF,
        // ChArc method 1: order-1 context-modelled LZ77 with STATIC per-context Huffman tables
        // transmitted in a model header (259 contexts, MSB-first 16-bit bit accumulator, non-canonical
        // [count][symbols] table layout, flat 64 KiB ring). Decoded by XChArcDecoder in
        // XArchive/Algos/xcharcdecoder.*; method 0 is stored and reuses HANDLE_METHOD_STORE. Append at
        // the TRUE tail of the HANDLE_METHOD enum in Formats/xbinary.h.
        HANDLE_METHOD_CHARC,
        // install4j/exe4j launcher payload codec: one constant XOR byte (0x88) over the whole member,
        // length preserving, so FPART_PROP_COMPRESSEDSIZE == FPART_PROP_UNCOMPRESSEDSIZE. Append at the
        // TRUE tail of the HANDLE_METHOD enum in Formats/xbinary.h so persisted ids do not move.
        // IMPORTANT: do NOT give it an else-if arm of its own in XDecompress::decompress - that overruns
        // MSVC's block-nesting limit and the whole TU fails with C1061 (measured). The edits below
        // instead fold it into the existing HANDLE_METHOD_XOR_A9 arm, which adds no nesting level; it
        // also has to be added to the whole-buffer method list that materialises packed/unpacked, and it
        // requires FPART_PROP_UNCOMPRESSEDSIZE, which XInstall4jSFX always publishes.
        HANDLE_METHOD_XOR_88,
        // // ARNI member codec: plain Yoshizaki LZHUF - LZSS over an adaptive Huffman tree
        // // - with no framing and no method field; dist variant 1, F = 0x3c, THRESHOLD =
        // // 2, no end symbol, MAX_FREQ 0x8000, 0x2000-byte ring prefilled with 0x20, i.e.
        // // XLZHUFDecoder::getOptions(1, 1, 0, false, false, false) - the same parameter
        // // set HANDLE_METHOD_ZTC and HANDLE_METHOD_SBX_LZHUF use, so this needs a
        // // dispatch and not a decoder.  Its arm goes in the FLAT helper
        // // decArc5WholeBuffer() in XArchive/core/xdecompress.cpp, next to
        // // HANDLE_METHOD_SBX_LZHUF, so it adds no block-nesting level (C1061).  It must
        // // ALSO be added to the buffered-decoder method group in XDecompress::decompress;
        // // it requires FPART_PROP_UNCOMPRESSEDSIZE, which XArniSFX always publishes.
        // // Appended at the TRUE tail of the enum so persisted ids do not move.
        HANDLE_METHOD_ARNI_LZHUF,
        // HP NewWave "<FC>LZW" member codec: twelve-bit MSB-first LZW with TIFF-style early width change
        // that RESTARTS itself - dictionary, code width and previous phrase - the moment the free slot
        // reaches 0xFFF, instead of widening to a thirteenth bit.  Decoded by XNewWaveLZWDecoder.  It
        // must ALSO be added to the whole-buffer method list in XDecompress::decompress next to
        // HANDLE_METHOD_KBOOM_LZW, not only to the else-if arm, and it requires
        // FPART_PROP_UNCOMPRESSEDSIZE, which XLZWDArchive always publishes.  (At the time of writing the
        // tail entry is HANDLE_METHOD_ARNI_LZHUF; re-derive the tail at apply time.)
        HANDLE_METHOD_LZWD_LZW,
        // Nintendo LZ77 type 0x10 (LZ10): flag byte per 8 items, MSB first; a set bit is a 16-bit
        // big-endian reference (length = (hi >> 4) + 3, distance = low 12 bits + 1). The plaintext
        // length comes from the container header (FPART_PROP_UNCOMPRESSEDSIZE). Whole-buffer decoder
        // XArchive/Algos/xnintendolzdecoder.*; add to the buffered-decoder method group in
        // XDecompress::decompress (xdecompress.cpp) as well as the dispatch arm.
        HANDLE_METHOD_NINTENDO_LZ10,
        // Nintendo LZ77 type 0x11 (LZ11): same flag scheme, 2-4 byte references with lengths up to
        // 0x10110. Same decoder unit and the same two xdecompress.cpp registrations.
        HANDLE_METHOD_NINTENDO_LZ11,
        // Nintendo ASH0: symbol tree (9-bit leaves, 0x000-0x0FF literals, 0x100+ = length - 3) and
        // distance tree (11-bit leaves, 15 for My Pokemon Ranch) read from two big-endian word bit
        // streams; the header carries the distance stream offset at +8, the symbol stream starts at
        // +0xC. Whole-buffer decoder XArchive/Algos/xash0decoder.*; same two xdecompress.cpp
        // registrations as HANDLE_METHOD_NINTENDO_LZ10.
        HANDLE_METHOD_ASH0,
        // Apple Data Compression (UDCO disk images, blkx stripe type 0x80000004): byte-oriented
        // LZ77, literal runs of 1..128, short copies (3..18 @ 1..1024) and long copies
        // (4..67 @ 1..65536). Streaming decoder XArchive/Algos/xadcdecoder.*, called by XDMG
        // per stripe with the stripe's exact output size; not dispatched through xdecompress.cpp.
        HANDLE_METHOD_ADC,
        // Append at the TRUE TAIL of the HANDLE_METHOD enum, after HANDLE_METHOD_ASH0, so persisted ids
        // do not move. Preceding comment to carry: "BWCF member method 1: plain Yoshizaki LZHUF - LZSS
        // over an adaptive Huffman tree - with no framing; dist variant 1, F = 0x3c, THRESHOLD = 2, no
        // end symbol, MAX_FREQ 0x8000, 0x2000-byte ring prefilled with 0x20, i.e.
        // XLZHUFDecoder::getOptions(1, 1, 0, false, false, false) - the same parameter set
        // HANDLE_METHOD_ZTC, HANDLE_METHOD_SBX_LZHUF and HANDLE_METHOD_ARNI_LZHUF use, so this needs a
        // dispatch and NOT a decoder. Its arm goes in the FLAT helper decArc5WholeBuffer() in
        // XArchive/core/xdecompress.cpp next to HANDLE_METHOD_ARNI_LZHUF, so it adds no block-nesting
        // level (C1061). It must ALSO be added to the buffered-decoder method group in
        // XDecompress::decompress; it requires FPART_PROP_UNCOMPRESSEDSIZE, which XBWCFArchive always
        // publishes. Method 3 is stored and reuses HANDLE_METHOD_STORE."
        HANDLE_METHOD_BWCF_LZHUF,
        // // "GENIUS LIBRARY" (.GPL) compressed member: NOT one PKWARE DCL Implode stream but a CHAIN of
        // them -
        // // [quint32 packed length][one complete DCL stream] repeated until 8 bytes are left, then
        // [quint32
        // // plaintext length][quint32 CRC-32]. Each block restarts the dictionary and carries its own
        // prelude and
        // // end-of-stream code, so HANDLE_METHOD_PKWARE_DCL_IMPLODE cannot be pointed at it; the block
        // walk lives
        // // in XGeniusLibraryDecoder (Algos/xgeniuslibrarydecoder.*) and the explode inside it is the
        // existing
        // // XDclDecoder, so no new codec maths is added. The trailing CRC-32 is the EDB88320 accumulator
        // seeded
        // // with 0xFFFFFFFF and left UNFINALISED, i.e. XBinary::_getCRC32 as it stands. Besides the arm
        // in
        // // decArc5WholeBuffer() it must ALSO be added to the whole-buffer method list in
        // // XDecompress::decompress, next to HANDLE_METHOD_PKWARE_DCL_IMPLODE; it requires
        // // FPART_PROP_UNCOMPRESSEDSIZE, which XGeniusLibrary always publishes. Appended at the TRUE
        // tail of the
        // // HANDLE_METHOD enum so persisted ids do not move. (At the time of writing the tail entry is
        // // HANDLE_METHOD_LZWD_LZW - re-derive the tail at apply time.)
        HANDLE_METHOD_GENIUS_BLOCKS,
        // Softronics "Compressed File" 2.00 member codec: the GIF dialect of LZW - 9..12 bit codes,
        // LSB-first, clear = 0x100, end = 0x101, first free slot = 0x102, no early change and no block
        // padding - i.e. XSharedLZWDecoder::OPTIONS with bHasClearCode and bHasEndCode set and everything
        // else at its default.  This needs a dispatch and not a decoder.  Its arm goes in the FLAT helper
        // decArc5WholeBuffer() in XArchive/core/xdecompress.cpp, next to HANDLE_METHOD_ZPAK_LZW, so it
        // adds no block-nesting level (C1061).  It must ALSO be added to the whole-buffer method group in
        // XDecompress::decompress; it requires FPART_PROP_UNCOMPRESSEDSIZE, which XSoftronics always
        // publishes.  Appended at the TRUE tail of the enum so persisted ids do not move.
        HANDLE_METHOD_SOFTRONICS_LZW,
    };

    struct PM_INFO {
        HANDLE_METHOD hm[4];
    };

    enum CRYPTO_METHOD {  // Obsolete
        CRYPTO_METHOD_UNKNOWN = 0,
        CRYPTO_METHOD_NONE,
        CRYPTO_METHOD_ZIPCRYPTO,
        CRYPTO_METHOD_AES128,
        CRYPTO_METHOD_AES192,
        CRYPTO_METHOD_AES256
    };

    enum FPART_PROP {
        FPART_PROP_UNKNOWN = 0,
        FPART_PROP_HANDLEMETHOD,
        FPART_PROP_HANDLEMETHOD2,
        FPART_PROP_HANDLEMETHOD3,
        FPART_PROP_COMPRESSEDSIZE,
        FPART_PROP_COMPRESSEDSIZE2,
        FPART_PROP_COMPRESSEDSIZE3,
        FPART_PROP_UNCOMPRESSEDSIZE,
        FPART_PROP_UNCOMPRESSEDSIZE2,
        FPART_PROP_UNCOMPRESSEDSIZE3,
        FPART_PROP_STREAMOFFSET,
        FPART_PROP_STREAMSIZE,
        FPART_PROP_STREAMUNPACKEDSIZE,
        FPART_PROP_STREAMOFFSET2,      // BCJ2: call LZMA archive offset
        FPART_PROP_STREAMSIZE2,        // BCJ2: call LZMA compressed size
        FPART_PROP_STREAMOFFSET3,      // BCJ2: jmp LZMA archive offset
        FPART_PROP_STREAMSIZE3,        // BCJ2: jmp LZMA compressed size
        FPART_PROP_STREAMOFFSET4,      // BCJ2: range coder archive offset
        FPART_PROP_STREAMSIZE4,        // BCJ2: range coder size
        FPART_PROP_HANDLEMETHOD4,      // BCJ2: main LZMA compress method
        FPART_PROP_UNCOMPRESSEDSIZE4,  // BCJ2: main LZMA uncompressed size
        FPART_PROP_SUBSTREAMOFFSET,
        FPART_PROP_CRC_TYPE,
        FPART_PROP_RESULTCRC,
        FPART_PROP_UNCOMPRESSEDCRC,
        FPART_PROP_UNCOMPRESSEDCRC2,
        FPART_PROP_UNCOMPRESSEDCRC3,
        FPART_PROP_DATETIME,
        FPART_PROP_ENCRYPTED,
        FPART_PROP_FILETYPE,
        FPART_PROP_TYPE,
        FPART_PROP_WIDTH,
        FPART_PROP_HEIGHT,
        FPART_PROP_BITSPERCOMPONENT,
        FPART_PROP_INFO,
        FPART_PROP_EXT,
        FPART_PROP_ORIGINALNAME,
        FPART_PROP_WINDOWSIZE,
        FPART_PROP_FILEMODE,
        FPART_PROP_ISFOLDER,
        FPART_PROP_ISSOLID,
        FPART_PROP_UID,
        FPART_PROP_GID,
        FPART_PROP_LINKNAME,
        FPART_PROP_COMPRESSPROPERTIES,  // Compression algorithm properties (e.g., LZMA dictionary size)
        FPART_PROP_COMPRESSPROPERTIES2,
        FPART_PROP_COMPRESSPROPERTIES3,
        FPART_PROP_AESKEY,  // AES encryption key derivation parameters (salt, IV, etc.)
        FPART_PROP_USERNAME,
        FPART_PROP_GROUPNAME,
        FPART_PROP_DEVVERSION,
        FPART_PROP_PREFIX,
        FPART_PROP_HEADER_OFFSET,
        FPART_PROP_HEADER_SIZE,
        FPART_PROP_OPTHEADER_OFFSET,
        FPART_PROP_OPTHEADER_SIZE,
        FPART_PROP_UUID,
        FPART_PROP_EXTRAFIELDOFFSET,
        FPART_PROP_EXTRAFIELDLENGTH,
        FPART_PROP_FILECOMMENTOFFSET,
        FPART_PROP_FILECOMMENTLENGTH,
        FPART_PROP_FLAGS,
        FPART_PROP_RESOURCEID,
        FPART_PROP_SOLIDFOLDERINDEX,  // Solid folder/block index within an archive (e.g., 7z folder index)
        FPART_PROP_FILEMD5,           // MD5 hash of the entire archive file (hex string, set during initUnpack)
        FPART_PROP_MTIME,             // Modification time (QDateTime)
        FPART_PROP_CTIME,             // Creation time / birth time (QDateTime; on Unix: inode change time)
        FPART_PROP_ATIME,             // Last access time (QDateTime)
        FPART_PROP_ISREADONLY,        // Windows FILE_ATTRIBUTE_READONLY / Unix write-permission absent (bool)
        FPART_PROP_ISHIDDEN,          // Windows FILE_ATTRIBUTE_HIDDEN (bool)
        FPART_PROP_ISSYSTEM,          // Windows FILE_ATTRIBUTE_SYSTEM (bool)
        FPART_PROP_ISARCHIVE,         // Windows FILE_ATTRIBUTE_ARCHIVE (bool)
        FPART_PROP_ISCOMMENTPRESENT,  // Archive record has a comment (bool)
        FPART_PROP_COLORSPACE,        // PDF image color space (e.g., "/DeviceRGB", "/DeviceGray", "/Indexed")
        FPART_PROP_BASECOLORSPACE,    // PDF indexed image base color space (e.g., "/DeviceRGB")
        FPART_PROP_PALETTE,           // PDF indexed image palette data (QByteArray)
        FPART_PROP_SUBTYPE,           // PDF stream subtype (e.g., "/Image", "/Form")
        FPART_PROP_FILTERNAME,        // PDF filter name (e.g., "/FlateDecode", "/DCTDecode")
        FPART_PROP_CCITTK,            // CCITT /K parameter (-1=Group4, 0=Group3 1D, >0=Group3 2D)
        // BCJ2 per-stream AES decryption properties (for AES-encrypted 7z BCJ2 archives)
        FPART_PROP_BCJ2_AES_PROPS_0,   // AES properties for BCJ2 main stream
        FPART_PROP_BCJ2_AES_UNPACK_0,  // AES output size for BCJ2 main stream (= LZMA2 compressed size)
        FPART_PROP_BCJ2_AES_PROPS_1,   // AES properties for BCJ2 call stream
        FPART_PROP_BCJ2_AES_UNPACK_1,  // AES output size for BCJ2 call stream
        FPART_PROP_BCJ2_AES_PROPS_2,   // AES properties for BCJ2 jmp stream
        FPART_PROP_BCJ2_AES_UNPACK_2,  // AES output size for BCJ2 jmp stream
        FPART_PROP_BCJ2_AES_PROPS_3,   // AES properties for BCJ2 range stream
        FPART_PROP_BCJ2_AES_UNPACK_3,  // AES output size for BCJ2 range stream
        FPART_PROP_PASSWORD_MODIFIER,  // ARJ garble password modifier byte
        FPART_PROP_GEN,                // PDF object generation number (for the per-object decryption key)
        FPART_PROP_RAR5_HASHMAC,       // RAR5 stored hash uses the password-derived MAC transform
        // Zero-based logical record index for HANDLE_METHOD_ARCHIVE_STREAM.
        FPART_PROP_ARCHIVE_RECORD_INDEX,
        // Opaque identity digest for HANDLE_METHOD_ARCHIVE_STREAM.  It is not a
        // coordinate and resolves to nothing on any device; it exists so that
        // two members whose published metadata is otherwise identical still
        // have distinguishable records (see XBinary::markArchiveStreamRecord).
        FPART_PROP_ARCHIVE_RECORD_TOKEN,
        // Optional native output/install directory, populated only by formats that store the
        // path separately from the filename (e.g. NSIS SetOutPath / $OUTDIR). ORIGINALNAME still
        // carries the full relative path; this is the format-native directory value and is only
        // surfaced in the UI's advanced mode.
        FPART_PROP_OPTIONAL_PATH,
        // Exact method description supplied by a metadata provider that cannot
        // expose native coder properties (notably the compiled 7-Zip source).
        // HANDLEMETHOD remains a numeric HANDLE_METHOD; this companion keeps
        // provider text such as "LZMA2:12" without corrupting that contract.
        // Keep new properties at the end so persisted values do not change.
        FPART_PROP_REPORTEDMETHOD,
        // Host platform reported by an archive provider (for example,
        // "Windows" or "Unix").  Kept separate from FILEMODE/attribute bits.
        FPART_PROP_HOSTOS,
        // Non-CRC content digest as provider-supplied hexadecimal text and its
        // algorithm name (MD5/SHA1/SHA256, etc.).  RESULTCRC remains numeric.
        FPART_PROP_CHECKSUM,
        FPART_PROP_CHECKSUMTYPE,
        // FPART_PROP_NEEDCONVERT
        // FPART_PROP_COMPRESSION_OPTION_0,
        // FPART_PROP_COMPRESSION_OPTION_1,
        // Container header fields kept so an archive can be reproduced
        // byte-for-byte: without them a repack invents its own.
        FPART_PROP_VERSIONMADEBY,
        FPART_PROP_VERSIONNEEDED,
        FPART_PROP_INTERNALATTRIBUTES,
        FPART_PROP_EXTERNALATTRIBUTES,
        // Individual general-purpose flag bits, named so a listing says what a
        // record is rather than leaving the reader to decode a bit mask.
        FPART_PROP_ISUTF8NAME,
        FPART_PROP_HASDATADESCRIPTOR,
        FPART_PROP_ISSTRONGENCRYPTED,
        // Readable forms of VERSIONMADEBY / VERSIONNEEDED: "2.0" and the host
        // system that wrote the entry. The numeric fields above stay as they
        // are, because a byte-exact repack has to write them back verbatim.
        FPART_PROP_VERSION,
        FPART_PROP_VERSIONCREATED,
        FPART_PROP_HOSTSYSTEM,
        // Raw bytes, not just the offset/length pair, so a repack can put them
        // back. The local and central extra fields are separate because a
        // container is free to differ between the two.
        FPART_PROP_EXTRAFIELD,
        FPART_PROP_EXTRAFIELDLOCAL,
        FPART_PROP_FILECOMMENT,
        // Which encoder produced a compressed stream, read from the stream's
        // own block layout rather than from anything the container claims.
        FPART_PROP_ENCODER
    };

    enum UNPACK_PROP {
        UNPACK_PROP_UNKNOWN = 0,
        UNPACK_PROP_PASSWORD,
        UNPACK_PROP_FIXFILENAMES,    // Sanitize filenames for current OS; handle duplicates with _2, _3; treat symlinks as folders
        UNPACK_PROP_NOCRC,           // Deprecated: use UNPACK_PROP_CHECKCRC
        UNPACK_PROP_CHECKCRC,        // Compatibility master switch for every stored checksum
        UNPACK_PROP_OVERWRITEFILES,  // Replace files already present in the result directory
        UNPACK_PROP_CHECKCRC32,      // Check CRC-32 values
        UNPACK_PROP_CHECKCRC16,      // Check format-designated CRC-16 values
        UNPACK_PROP_CHECKCRC16ARC,   // Check CRC-16/ARC values
        UNPACK_PROP_CHECKADLER32,    // Check Adler-32 values
        UNPACK_PROP_CHECKRAR14,      // Check the RAR 1.4 rotate/add checksum
        UNPACK_PROP_METADATAONLY,    // Enumerate bounded directory metadata without requiring decodable payload streams
        // Maximum number of logical bytes a single member may produce. The
        // property is optional; when present it must be a non-negative qint64.
        UNPACK_PROP_MAX_OUTPUT_SIZE,
        // Optional numeric Windows code page for legacy archive metadata and
        // password bytes. A zero or missing value requests format inference.
        UNPACK_PROP_CODEPAGE,
        // Exact raw password bytes for formats whose legacy password encoding
        // is not self-describing. This takes precedence over PASSWORD there.
        UNPACK_PROP_PASSWORD_BYTES,
        // XFU-015 output-ceiling policy vocabulary. Appended at the tail so every
        // existing enumerator keeps its numeric value. Nothing reads these yet;
        // resolveUnpackOutputPolicy() supplies defaults when a key is absent. See
        // !TODO/xfu015_output_ceiling_design.md.
        UNPACK_PROP_MAX_TOTAL_OUTPUT_SIZE,   // qint64: aggregate produced bytes per operation
        UNPACK_PROP_MAX_ENTRY_COUNT,         // qint64: member count per operation
        UNPACK_PROP_MAX_MEMORY_OUTPUT_SIZE,  // qint64: cap for in-memory (QByteArray) routes
        UNPACK_PROP_REQUIRE_FREE_SPACE,      // bool: opt-in destination free-space preflight
        UNPACK_PROP_MAX_EXPANSION_RATIO,     // reserved; deliberately never read in this plan
        UNPACK_PROP_CONTINUEONERROR,         // bool: folder extraction skips members that fail to unpack instead of aborting the archive
        // bool: leave an already-present destination FILE untouched instead of
        // replacing it (unzip -n, 7-Zip -aos).  Archive-internal name collisions
        // keep their existing duplicate-suffix handling, and directory entries are
        // unaffected, so this can only ever write less than a default run.
        UNPACK_PROP_SKIPEXISTINGFILES,
        // Read supported guest filesystems inside virtual disks instead of exporting disk.raw.
        UNPACK_PROP_DISK_FILESYSTEM,
        // Legacy collision-rename style inside the common folder transaction.
        UNPACK_PROP_LEGACY_RENAME,
        // Expose UU/base64 transport payloads using their declared names.
        UNPACK_PROP_TRANSPORT_ONLY
    };

    // Accounts temporary decoder memory against the process-wide unpack
    // budget carried by UNPACK_PROP_MAX_OUTPUT_SIZE.  Reservations are
    // thread-safe, non-copyable, and automatically released on destruction.
    // A missing limit remains source-compatible (unbounded), but its reserved
    // bytes still count while any bounded unpack operation is active.
    class UNPACK_MEMORY_RESERVATION {
    public:
        UNPACK_MEMORY_RESERVATION();
        ~UNPACK_MEMORY_RESERVATION();

        bool acquire(const QMap<UNPACK_PROP, QVariant> &mapProperties, qint64 nSize);
        bool resize(qint64 nSize);
        void release();
        bool isActive() const;
        qint64 size() const;

    private:
        Q_DISABLE_COPY(UNPACK_MEMORY_RESERVATION)

        qint64 m_nSize;
        qint64 m_nLimit;
        bool m_bActive;
    };

    // Journals filesystem publications made by one extract-to-folder
    // operation.  Existing files are moved to private, same-filesystem
    // backups before replacement; newly published files and directories are
    // removed in reverse order if the operation does not commit.  The class
    // deliberately has no PDSTRUCT dependency so rollback still runs after
    // cancellation or progress-owner destruction.
    class UNPACK_FOLDER_TRANSACTION {
    public:
        explicit UNPACK_FOLDER_TRANSACTION(const QString &sRootPath);
        ~UNPACK_FOLDER_TRANSACTION();

        bool isValid() const;
        bool ensureDirectory(const QString &sDirectoryPath);
        // Call prepareFile immediately before publishing a verified temporary,
        // then markFilePublished only after its rename/QSaveFile commit succeeds.
        bool prepareFile(const QString &sFilePath);
        bool markFilePublished(const QString &sFilePath);
        bool commit();
        bool rollback();
        QString errorString() const;
        QString recoveryPath() const;

    private:
        Q_DISABLE_COPY(UNPACK_FOLDER_TRANSACTION)

        class IMPL;
        IMPL *m_pImpl;
    };

    virtual QMap<UNPACK_PROP, QVariant> getDefaultUnpackProperties();
    bool hasUnpackCRC(PDSTRUCT *pPdStruct = nullptr);

    // XFU-015 output-ceiling policy. Operation budgets are live on the native
    // streaming, legacy RECORD, and selected custom-reader routes. Explicit
    // aggregate/count controls enforce; absent defaults remain shadow-metered
    // until all custom writers are covered. See !TODO/xfu015_output_ceiling_design.md.

    // The resolved numeric policy. -1 means "no ceiling on this axis". Produced by
    // resolveUnpackOutputPolicy(), which substitutes the design defaults for any
    // absent key and treats an explicit negative value as caller-declared unlimited.
    struct OUTPUT_POLICY {
        qint64 nMaxEntryOutputSize;   // per member
        qint64 nMaxTotalOutputSize;   // aggregate per operation
        qint64 nMaxEntryCount;        // member count per operation
        qint64 nMaxMemoryOutputSize;  // in-memory (QByteArray) routes
        qint64 nMaxExpansionRatio;    // reserved; -1 = absent (no ratio ceiling)
        bool bRequireFreeSpace;       // opt-in free-space preflight
    };

    // One operation-scoped budget, always held by QSharedPointer and never copied
    // by value, so a DATAPROCESS_STATE copy (e.g. xacedecoder's writeState =
    // *pDecompressState) shares the same counters instead of resetting them. The
    // debit inequality uses overflow-safe subtraction rather than addition.
    class OUTPUT_BUDGET {
    public:
        enum REFUSAL {
            REFUSAL_NONE = 0,
            REFUSAL_ENTRY,    // a single member exceeded the per-entry limit
            REFUSAL_TOTAL,    // aggregate production exceeded the per-operation limit
            REFUSAL_ENTRIES,  // member count exceeded the per-operation limit
            REFUSAL_MEMORY    // an in-memory route exceeded the memory limit
        };

        OUTPUT_BUDGET()
            : m_nEntryLimit(-1),
              m_nTotalLimit(-1),
              m_nMaxEntries(-1),
              m_nMemoryLimit(-1),
              m_nEntryWritten(0),
              m_nTotalWritten(0),
              m_nEntryCount(0),
              m_refusal(REFUSAL_NONE),
              m_nRefusedIndex(-1),
              m_bEnforcing(false)
        {
        }

        void setLimits(qint64 nEntryLimit, qint64 nTotalLimit, qint64 nMaxEntries, qint64 nMemoryLimit)
        {
            m_nEntryLimit = nEntryLimit;
            m_nTotalLimit = nTotalLimit;
            m_nMaxEntries = nMaxEntries;
            m_nMemoryLimit = nMemoryLimit;
        }

        // Explicit aggregate/member-count limits are enforcement requests. In
        // that mode only explicitly supplied axes are armed; an explicit -1
        // therefore disables that axis without accidentally enabling defaults
        // on the others. With neither key present, all generous defaults remain
        // shadow-metered until every custom output route is covered.
        void configureForProperties(const OUTPUT_POLICY &policy, const QMap<UNPACK_PROP, QVariant> &mapProperties)
        {
            m_bEnforcing = mapProperties.contains(UNPACK_PROP_MAX_TOTAL_OUTPUT_SIZE) || mapProperties.contains(UNPACK_PROP_MAX_ENTRY_COUNT);
            if (m_bEnforcing) {
                setLimits(mapProperties.contains(UNPACK_PROP_MAX_OUTPUT_SIZE) ? policy.nMaxEntryOutputSize : -1,
                          mapProperties.contains(UNPACK_PROP_MAX_TOTAL_OUTPUT_SIZE) ? policy.nMaxTotalOutputSize : -1,
                          mapProperties.contains(UNPACK_PROP_MAX_ENTRY_COUNT) ? policy.nMaxEntryCount : -1,
                          mapProperties.contains(UNPACK_PROP_MAX_MEMORY_OUTPUT_SIZE) ? policy.nMaxMemoryOutputSize : -1);
            } else {
                setLimits(policy.nMaxEntryOutputSize, policy.nMaxTotalOutputSize, policy.nMaxEntryCount, policy.nMaxMemoryOutputSize);
            }
        }
        bool isEnforcing() const
        {
            return m_bEnforcing;
        }

        // Exact-limit accepts, limit+1 refuses, size 0 accepts, never multiplies.
        static bool withinLimit(qint64 nWritten, qint64 nLimit, qint64 nSize)
        {
            if (nLimit < 0) return true;
            return !((nWritten > nLimit) || (nSize > (nLimit - nWritten)));
        }

        // Charge produced bytes against the current entry and the operation total.
        bool debit(qint64 nSize)
        {
            if (nSize < 0) {
                m_refusal = REFUSAL_ENTRY;
                return false;
            }
            if (!withinLimit(m_nEntryWritten.loadRelaxed(), m_nEntryLimit, nSize)) {
                m_refusal = REFUSAL_ENTRY;
                return false;
            }
            if (!withinLimit(m_nTotalWritten.loadRelaxed(), m_nTotalLimit, nSize)) {
                m_refusal = REFUSAL_TOTAL;
                return false;
            }
            m_nEntryWritten.fetchAndAddRelaxed(nSize);
            m_nTotalWritten.fetchAndAddRelaxed(nSize);
            return true;
        }

        // Reset the per-entry meter at each new member and enforce the member count.
        bool beginEntry(qint32 nIndex, const QString &sName)
        {
            m_nEntryWritten.storeRelaxed(0);
            const qint64 nCount = m_nEntryCount.fetchAndAddRelaxed(1) + 1;
            if ((m_nMaxEntries >= 0) && (nCount > m_nMaxEntries)) {
                m_refusal = REFUSAL_ENTRIES;
                m_nRefusedIndex = nIndex;
                m_sRefusedName = sName;
                return false;
            }
            return true;
        }

        REFUSAL refusal() const
        {
            return m_refusal;
        }
        qint32 refusedIndex() const
        {
            return m_nRefusedIndex;
        }
        QString refusedName() const
        {
            return m_sRefusedName;
        }
        qint64 memoryLimit() const
        {
            return m_nMemoryLimit;
        }
        // Read-only meters for the shadow log; debit() above is unchanged.
        qint64 entryWritten() const
        {
            return m_nEntryWritten.loadRelaxed();
        }
        qint64 totalWritten() const
        {
            return m_nTotalWritten.loadRelaxed();
        }
        qint64 entryLimit() const
        {
            return m_nEntryLimit;
        }
        qint64 totalLimit() const
        {
            return m_nTotalLimit;
        }

        // Non-enforcing budgets still use the shadow hook at call sites. Enforced
        // failures return before this hook, so one breach is never reported as
        // both a refusal and a shadow observation.
        static void noteShadowRefusal(const OUTPUT_BUDGET *pBudget);
        static qint64 shadowRefusalCount()
        {
            return s_nShadowRefusals.loadRelaxed();
        }
        static void resetShadowRefusals()
        {
            s_nShadowRefusals.storeRelaxed(0);
        }

    private:
        Q_DISABLE_COPY(OUTPUT_BUDGET)
        qint64 m_nEntryLimit;
        qint64 m_nTotalLimit;
        qint64 m_nMaxEntries;
        qint64 m_nMemoryLimit;
        QAtomicInteger<qint64> m_nEntryWritten;
        QAtomicInteger<qint64> m_nTotalWritten;
        QAtomicInteger<qint64> m_nEntryCount;
        REFUSAL m_refusal;
        qint32 m_nRefusedIndex;
        QString m_sRefusedName;
        bool m_bEnforcing;
        static QAtomicInteger<qint64> s_nShadowRefusals;  // XFU-015 shadow validation counter
    };

    static bool resolveUnpackOutputPolicy(const QMap<UNPACK_PROP, QVariant> &mapProperties, OUTPUT_POLICY *pPolicy);

    struct DATAPROCESS_STATE {
        QIODevice *pDeviceInput;
        QIODevice *pDeviceOutput;
        qint64 nInputOffset;
        qint64 nInputLimit;
        qint64 nProcessedOffset;  // First decoded byte to write.
        qint64 nProcessedLimit;   // Bytes to write after nProcessedOffset; -1 means to end.
        QMap<FPART_PROP, QVariant> mapProperties;
        QMap<UNPACK_PROP, QVariant> mapUnpackProperties;
        QSharedPointer<OUTPUT_BUDGET> spOutputBudget;  // XFU-015: operation output budget (null until wired)
        bool bReadError;
        bool bWriteError;
        qint64 nCountInput;
        qint64 nCountOutput;
        char *pInputBuffer;        // Opt
        qint32 nInputBufferSize;   // Opt
        char *pOutputBuffer;       // Opt
        qint32 nOutputBufferSize;  // Opt
    };

    struct ARCHIVERECORD {
        qint64 nStreamOffset;
        qint64 nStreamSize;
        QMap<FPART_PROP, QVariant> mapProperties;
    };

    struct UNPACK_STATE {
        qint64 nCurrentOffset;
        qint64 nTotalSize;
        qint32 nCurrentIndex;
        qint32 nNumberOfRecords;
        QMap<UNPACK_PROP, QVariant> mapUnpackProperties;
        QSharedPointer<OUTPUT_BUDGET> spOutputBudget;     // XFU-015: operation output budget (null until wired)
        QMap<FPART_PROP, QVariant> mapArchiveProperties;  // Archive-level properties (e.g., FPART_PROP_FILEMD5)
        void *pContext;                                   // Format-specific context
        // Opaque XArchive streaming-session identity.  It is deliberately
        // separate from archive properties so callers never observe internal
        // source-validation metadata in records or format property maps.
        QByteArray baUnpackSourceToken;
    };

    enum PATH_MODE {
        PATH_MODE_DEFAULT = 0,
        PATH_MODE_RELATIVE = 1,  // Store relative paths from base path
        PATH_MODE_BASENAME = 2,  // Store only filename (no directories)
        PATH_MODE_ABSOLUTE = 3   // Store absolute paths
    };

    enum PACK_PROP {
        PACK_PROP_UNKNOWN = 0,
        PACK_PROP_COMPRESSMETHOD,    // Compression method
        PACK_PROP_COMPRESSIONLEVEL,  // Compression level (0-9, -1 for default)
        PACK_PROP_ENCRYPTIONMETHOD,  // Encryption method
        PACK_PROP_PASSWORD,          // Password for encryption
        PACK_PROP_PATHMODE,          // Path storage mode
        PACK_PROP_BASEPATH,          // Base path for relative path calculation
        PACK_PROP_OUTPUT_FORMAT,     // Output format (for multi-format packers)
    };

    struct PACK_STATE {
        QIODevice *pDevice;  // Output device for the archive
        QMap<PACK_PROP, QVariant> mapProperties;
        qint64 nCurrentOffset;    // Current write position in archive
        qint32 nNumberOfRecords;  // Number of records added so far
        void *pContext;           // Format-specific context (cast to format's context struct)
    };

    static qint32 _readDevice(char *pBuffer, qint32 nBufferSize, DATAPROCESS_STATE *pState);
    static qint32 _readDevice(DATAPROCESS_STATE *pState);
    static qint32 _writeDevice(const char *pBuffer, qint32 nBufferSize, DATAPROCESS_STATE *pState);

    struct BYTE_COUNTS {
        qint64 nSize;
        qint64 nCount[256];  // TODO const
    };

    struct OS_STRING {
        qint64 nOffset;
        qint64 nSize;
        QString sString;
    };

    struct OFFSETSIZE {
        qint64 nOffset;
        qint64 nSize;
    };

    struct ADDRESSSIZE {
        XADDR nAddress;
        qint64 nSize;
    };

    struct RELADDRESSSIZE {
        qint64 nAddress;
        qint64 nSize;
    };

    enum FILEPART {
        FILEPART_UNKNOWN = 0,
        FILEPART_REGION = 1 << 0,
        FILEPART_SECTION = 1 << 1,
        FILEPART_SEGMENT = 1 << 2,
        FILEPART_HEADER = 1 << 4,
        FILEPART_OVERLAY = 1 << 5,
        FILEPART_RESOURCE = 1 << 6,
        FILEPART_DEBUGDATA = 1 << 7,
        FILEPART_STREAM = 1 << 8,
        FILEPART_SIGNATURE = 1 << 9,
        FILEPART_FOOTER = 1 << 10,
        FILEPART_DATA = 1 << 12,
        FILEPART_OBJECT = 1 << 13,
        FILEPART_TABLE = 1 << 14,
        FILEPART_VALUE = 1 << 15,
        FILEPART_ALL = 0xFFFFFFFF,
    };

    struct FPART {
        qint64 nFileOffset;
        qint64 nFileSize;
        XADDR nVirtualAddress;
        qint64 nVirtualSize;
        QString sName;
        FILEPART filePart;
        QMap<FPART_PROP, QVariant> mapProperties;
    };

    static quint32 getFPART_crc32(const FPART &fpart);

    struct _MEMORY_RECORD {
        qint64 nOffset;
        XADDR nAddress;
        // ADDRESS_SEGMENT segment;
        qint64 nSize;
        // MMT type; // TODO Use File_Part
        FILEPART filePart;  // File_Part
        qint32 nFilePartNumber;
        QString sName;
        qint32 nIndex;
        bool bIsVirtual;
        bool bIsInvisible;  // TODO
        // quint64 nID;
    };

    enum FORMATTYPE {
        FORMATTYPE_UNKNOWN = 0,
        FORMATTYPE_TEXT,
        FORMATTYPE_PLAINTEXT,
        FORMATTYPE_XML,
        FORMATTYPE_JSON,
        FORMATTYPE_CSV,
        FORMATTYPE_TSV
    };

    enum FT {
        FT_UNKNOWN = 0,
        FT_DATA,
        FT_REGION,  // For Memory regions
        FT_PROCESS,
        FT_BINARY,
        FT_BINARY16,
        FT_BINARY32,
        FT_BINARY64,
        FT_COM,
        FT_MSDOS,
        FT_DOS16M,
        FT_DOS4G,
        FT_NE,
        FT_LE,
        FT_LX,
        FT_PE,
        FT_PE32,
        FT_PE64,
        FT_ELF,
        FT_ELF32,
        FT_ELF64,
        FT_MACHO,
        FT_MACHO32,
        FT_MACHO64,
        FT_AMIGAHUNK,
        FT_ATARIST,
        FT_CLI_ASSEMBLY,
        // Extra
        FT_7Z,
        FT_ANDROIDASRC,
        FT_ANDROIDXML,
        FT_APK,
        FT_APKS,
        FT_AR,
        FT_TAR,
        FT_TAR_GZ,
        FT_TAR_BZIP2,
        FT_TAR_LZIP,
        FT_TAR_LZMA,
        FT_TAR_LZOP,
        FT_TAR_XZ,
        FT_TAR_Z,
        FT_TAR_ZSTD,
        FT_ARCHIVE,
        FT_CAB,
        FT_DEX,
        FT_DOCUMENT,
        FT_GIF,
        FT_BMP,
        FT_IMAGE,
        FT_VIDEO,
        FT_AUDIO,
        FT_IPA,
        FT_JAR,
        FT_JPEG,
        FT_MACHOFAT,
        FT_PDF,
        FT_DER,
        FT_PLAINTEXT,
        FT_PNG,
        FT_RAR,
        FT_TEXT,
        FT_TIFF,
        FT_UNICODE,
        FT_UNICODE_BE,
        FT_UNICODE_LE,
        FT_UPX,
        FT_XML,
        FT_UTF8,
        FT_ZIP,
        FT_GZIP,
        FT_ZLIB,
        FT_LHA,
        FT_ICO,
        FT_ICC,
        FT_INNOSETUP,
        FT_CUR,
        FT_MP3,
        FT_MP4,
        FT_XM,
        FT_RIFF,
        FT_AVI,
        FT_WEBP,
        FT_WAV,
        FT_SIGNATURE,
        FT_NPM,
        FT_NSIS,
        FT_DEB,
        FT_BWDOS16M,
        FT_JAVACLASS,
        FT_PYC,
        FT_CFBF,
        FT_TTF,
        FT_DJVU,
        FT_SZDD,
        FT_BZIP2,
        FT_ZSTD,
        FT_LZIP,
        FT_LZO,
        FT_COMPRESS,
        FT_XZ,
        FT_CPIO,
        FT_SQUASHFS,
        FT_ISO9660,
        FT_UDF,
        FT_MINIDUMP,
        FT_DMG,
        FT_STK,
        FT_PAL,
        FT_ARC,
        FT_FREEARC,
        FT_ARJ,
        FT_ACE,
        FT_BROTLI,
        FT_LZ4,
        FT_LZMA,
        FT_WIM,
        FT_RPM,
        FT_KWAJ,
        FT_ASAR,
        FT_XAR,
        FT_ZOO,
        FT_PDB,
        // Native readers added from the capability-gap audit.  Keep these at
        // the end so persisted numeric IDs of existing formats do not move.
        FT_WARC,
        FT_MTREE,
        FT_UU,
        FT_TAR_LZ4,
        FT_LZ5,
        FT_LIZARD,

        // XStaticUnpacker file types. Keep this block contiguous and do not
        // insert into it: numeric IDs and the inclusive static-type range are
        // both persistent contracts.
        FT_PE32_7ZSFX,
        FT_PE64_7ZSFX,
        FT_PE32_ACTUALINSTALLER,
        FT_PE64_ACTUALINSTALLER,
        FT_PE32_ADVANCEDINSTALLER,
        FT_PE64_ADVANCEDINSTALLER,
        FT_PE32_ASPACK,
        FT_PE32_AUTOIT,
        FT_PE64_AUTOIT,
        FT_PE32_BOXEDAPP,
        FT_PE64_BOXEDAPP,
        FT_PE32_CLICKTEAM,
        FT_PE64_CLICKTEAM,
        FT_PE32_CREATEINSTALL,
        FT_PE64_CREATEINSTALL,
        FT_PE32_ENIGMAVB,
        FT_PE64_ENIGMAVB,
        FT_PE32_FSG,
        FT_PE32_IEXPRESS,
        FT_PE64_IEXPRESS,
        FT_PE32_INNOSETUP,
        FT_PE64_INNOSETUP,
        FT_PE32_INSTALLFORGE,
        FT_PE64_INSTALLFORGE,
        FT_PE32_INSTALLSIMPLE,
        FT_PE64_INSTALLSIMPLE,
        FT_PE32_MEW,
        FT_CFBF_MSI,
        FT_PE32_NSIS,
        FT_PE64_NSIS,
        FT_PE32_NSPACK,
        FT_PE32_PETITE,
        FT_PE32_SFX,
        FT_PE64_SFX,
        FT_PE32_SMARTINSTALL,
        FT_PE64_SMARTINSTALL,
        FT_PE32_TARMA,
        FT_PE64_TARMA,
        FT_PE32_UPX,
        FT_PE64_UPX,
        FT_PE32_WINRARSFX,
        FT_PE64_WINRARSFX,
        FT_CFBF_WIX,
        FT_PE32_YODA,
        FT_PE32_WIXBURN,
        FT_PE64_WIXBURN,

        // Native readers appended after the stable XStaticUnpacker range.
        // Do not insert these between FT_PE32_7ZSFX and FT_PE64_WIXBURN:
        // XFormats::isStaticUnpackerFileType() relies on that contiguous range.
        FT_QUAKE_PAK,
        FT_DOOM_WAD,
        FT_BUILD_GRP,
        FT_SAR,
        FT_ARX,
        FT_ZPAQ,
        FT_BCM,
        FT_LPAQ8,
        FT_PEA,
        // Non-PE SFX identities are appended to preserve every existing FT ID.
        FT_ELF32_SFX,
        FT_ELF64_SFX,

        // Family-specific SFX identities. Keep these appended: FT numeric IDs
        // are persisted by callers and must not be renumbered.
        FT_PE32_ZIPSFX,
        FT_PE64_ZIPSFX,
        FT_ELF32_ZIPSFX,
        FT_ELF64_ZIPSFX,
        FT_PE32_RARSFX,
        FT_PE64_RARSFX,
        FT_ELF32_RARSFX,
        FT_ELF64_RARSFX,
        FT_PE32_CABSFX,
        FT_PE64_CABSFX,
        FT_ELF32_CABSFX,
        FT_ELF64_CABSFX,
        FT_PE32_FREEARCSFX,
        FT_PE64_FREEARCSFX,
        FT_ELF32_FREEARCSFX,
        FT_ELF64_FREEARCSFX,
        FT_PE32_ZPAQSFX,
        FT_PE64_ZPAQSFX,
        FT_ELF32_ZPAQSFX,
        FT_ELF64_ZPAQSFX,

        // Game/install media readers. Keep appended so every existing
        // persisted FT numeric ID remains stable.
        FT_CKP,
        FT_MPQ,
        FT_EDP,
        FT_BIGF,
        FT_ISCAB,

        // Parsec/PSM resource formats. Keep appended to preserve every
        // previously persisted FT numeric ID.
        FT_RIB,
        FT_PARSEC_ARCHIVE,
        FT_PMM,
        FT_SM8,

        // WebAssembly reader. Keep appended to preserve existing FT IDs.
        FT_WASM,

        // Parsec driver and music data formats. Keep appended so every
        // previously persisted FT numeric ID remains stable.
        FT_DTC,
        FT_DMA,
        FT_MUS,
        FT_SND,
        FT_PMA,
        FT_MDH,

        // InstallShield installer executables with embedded ISc( media
        // (XStaticUnpacker). Appended so persisted FT numeric IDs stay stable;
        // XFormats::isStaticUnpacker() lists these explicitly because they sit
        // outside the contiguous static-unpacker range above.
        FT_PE32_INSTALLSHIELD,
        FT_PE64_INSTALLSHIELD,

        // Legacy archive-family SFX identities. These are architecture-neutral
        // because the same payloads occur in DOS MZ/COM, Windows NE/PE, and
        // other executable stubs. Keep appended to preserve persisted IDs.
        FT_ARCSFX,
        FT_ARJSFX,
        FT_LHASFX,
        FT_ZIPSFX,
        FT_RARSFX,
        FT_CABSFX,
        FT_FREEARCSFX,
        FT_ZPAQSFX,

        // Single-stream Microsoft-era SFX identities. Appended to preserve
        // every existing persisted FT numeric ID.
        FT_GZIPSFX,
        FT_KWAJSFX,
        FT_SZDDSFX,

        // Store-only legacy container identities. Appended to preserve every
        // existing persisted FT numeric ID.
        FT_DESCENT_HOG,
        FT_C64_T64,
        FT_APPLESINGLE,

        // Store-only classic Macintosh and CP/M container identities.
        // Appended to preserve every existing persisted FT numeric ID.
        FT_MACBINARY,
        FT_RESOURCE_FORK,
        FT_CPM_LBR,

        // Strongly identified single-stream legacy compression formats,
        // decoded by the embedded BSD-licensed Ancient backend.
        FT_DMS,
        FT_PP20,
        FT_RNC,
        FT_TPWM,
        FT_FREEZE,
        FT_UNIX_PACK,

        // Historical printable transport encodings. Appended to preserve
        // every persisted numeric file-type identity.
        FT_BINHEX,
        FT_BTOA,
        FT_APPLE_2IMG,
        FT_WINTERMUTE_DCP,
        FT_PYINSTALLER_PYZ,
        FT_AMIGA_LZX,
        FT_MI10,
        FT_DEARK_LEGACY_ARCHIVE,
        FT_LIBDSK_IMAGE,
        FT_WOLF_VSWAP,
        FT_COMPACT_PRO,
        FT_DISK_DOUBLER,
        FT_DISK_DOUBLER_DDA2,
        FT_PYINSTALLER_SFX,

        // Fully bounded legacy table containers and the Atari LPAK stream.
        // Appended to preserve every existing persisted FT numeric ID.
        FT_LEGACY_CAT,
        FT_KA_ARCHIVE,
        FT_MLB_ARCHIVE,
        FT_LEGACY_RES,
        FT_LEGACY_RSC,
        FT_SHRINKWRAP_IMAGE,
        FT_LPAK,
        FT_DISKJUGGLER_CDI,
        FT_INSTALLSHIELD_BOOT,
        FT_SABDU_IMAGE,
        FT_COMPAQ_LZH,
        FT_INSA,
        FT_WISE_SFX,
        FT_EPFS_ARCHIVE,
        FT_STUNTS_DSI,
        FT_FINSTALL_ARCHIVE,
        FT_IS_STORED,
        FT_INSTALLSHIELD3_ARCHIVE,
        FT_EMT_IMAGE,
        FT_GPFPACK,
        FT_PAX,
        FT_SCF,
        FT_SOLITAIRE_DELUXE,
        FT_INSTALIT_DATA,
        FT_ARCV,
        FT_PIMP_SFX,
        FT_VISE_SFX,
        FT_FTCOMP,
        FT_DN_ARCHIVE,
        FT_FPAK,
        FT_SOFTPAQ1_SFX,
        FT_INSTALIT_SFX,
        FT_LIF_COMPRESSED,
        FT_JASC_ARCHIVE,
        FT_SSM_MODULE,
        FT_SHAR,
        FT_SSBOB,
        FT_IS_SKIN,
        FT_INSTALLSHIELD3_SFX,
        FT_GPINSTALL_SFX,
        FT_PE32_PFTW,
        FT_PE64_PFTW,
        FT_INSTALLSHIELD_LAUNCHER,
        FT_IS14_SFX,
        FT_MSDOS_COPYQM,
        FT_DSKEXP,
        FT_PE32_SETUPFACTORY,
        FT_PE64_SETUPFACTORY,
        FT_PE32_JUGGLOR,
        FT_SPIS,
        FT_SPISSFX,
        FT_FLS,
        FT_RTPATCH,
        FT_ARQ,
        FT_ARQSFX,
        FT_SQZ,
        FT_SQZSFX,
        FT_RTPATCHSFX,
        FT_AMIGA_ADF,
        FT_GODOT_PCK,
        FT_WBFS,
        FT_RVZ,

        // ARC2 legacy archive families.  Appended so persisted FT
        // numeric IDs of existing formats stay stable.
        FT_ALDUS,
        FT_BLUEBYTE_LIB,
        FT_BTH_PAK,
        FT_ARCV2,
        FT_AMPK,
        FT_AIX_BFF,
        FT_AR_PDP11,
        FT_ASYMETRIX,
        FT_BINARY2,
        FT_ASCEND,
        FT_ARCV4,
        FT_BVRP_PAC,
        FT_PCINSTALL,
        FT_BOO,
        FT_ARTIPACK,
        FT_BINSH_SFX,
        FT_AGIS,
        FT_BSN,
        FT_AODOS,
        FT_BZIP1,
        FT_INSTALLANYWHERE_SFX,
        FT_ASCEND_BACKUP,
        FT_BORLAND_PACK,
        FT_YENC,
        FT_QT_QM,
        FT_EML,
        FT_MHTML,
        FT_MBOX,
        FT_GETTEXT_MO,

        // TODO more
        // ARC3 extensions: append to preserve persisted identifiers.
        FT_VHD,
        FT_VDI,
        FT_QCOW2,
        FT_DISK_DOUBLER_DDAR,
        // Recovered handler ports; append without renumbering saved types.
        FT_VHDX,
        FT_SQLITE,
        FT_CPM_CRUNCH,
        FT_CPM_LZH,
        FT_UNIX_COMPACT,
        FT_GIT_OBJECT,
        FT_ALZ,
        FT_RZIP,
        FT_BZIP2SFX,
        FT_NTFS,
        FT_CHM,
        FT_DESCENT_HOG2,
        FT_BOHEMIA_PBO,
        // ARC4 corpus wave 1: formats the reference tool handles and XFU did not.
        FT_NETWARE_PACK2,
        FT_IBM_ZPAK,
        FT_NETWARE_PACK,
        FT_MSCOMPRESS_SZ,
        FT_MATHCAD_PACK,
        FT_PCOMM_OS2,
        FT_KOLIBRI_KPACK,
        FT_INFOGRAMES_PAK,
        FT_IBM_SPACK,
        FT_QDECK_QIP,
        FT_SWAG_PACKET,
        FT_MAXIS_MXS,
        FT_PALM_PDB,
        FT_SOLARIS_BOOT,
        FT_MWAVE_Z,
        // ARC4 corpus wave 2.
        FT_FINEREADER_PACK,
        FT_ECM_PACK,
        FT_DT_PACK,
        FT_NPACK,
        FT_POVLAB_LZH,
        FT_GST_PACK,
        FT_LZPIS2,
        FT_PRINTSHOP_DELUXE,
        FT_POWERBOARD_BBS,
        // ARC4 corpus wave 3 (ported from legacy handlers).
        FT_SILMARILS,
        // ARC4 corpus wave 4 (ported from legacy handlers).
        FT_IS11,
        FT_EA,
        FT_SOFTPAQ_2,
        FT_GKSETUP,
        FT_EALIB,
        FT_MVA,
        FT_HFE,
        FT_SW,
        FT_SWAG,
        FT_QNX_BASE,
        FT_FLD,
        FT_MEGATECH_VOL,
        FT_QUANTUM,
        FT_HUFF,
        FT_JGPAK,
        FT_LZDIET,
        FT_RECOGNITA,
        FT_SLS,
        FT_MARC,
        FT_OPC,
        FT_NID,
        FT_PKT,
        FT_RSVK,
        FT_SAF,
        FT_STYLUS,
        FT_GAMOS,
        FT_GLU,
        FT_IGF1,
        FT_IRIX_SA,
        FT_LZHCXP,
        FT_PACKIT,
        FT_QUALITAS,
        FT_INTEDU_FT,
        FT_PC_SECURE,
        FT_STORK,
        FT_GOB2,
        FT_HAP,
        FT_HDCOPY,
        FT_HZL,
        FT_IGF2,
        FT_SETTLERS_FT,
        FT_SOS,
        FT_JAM,
        FT_JETBBS,
        FT_JM93,
        FT_KRML,
        FT_LOFI,
        FT_LZV1,
        FT_PAPERPORT,
        FT_PM_DISKCOPY,
        FT_SEA_DATA,
        FT_SQ,
        FT_EXE_EBOOKCREATOR,
        FT_IVT,
        FT_JBF,
        FT_RCF,
        FT_RIVERSOFT,
        FT_EXE_SBOOKBUILDER,
        FT_FMC1,
        FT_MAKESELF,
        FT_NEXTSTEP_DISKIMAGE,
        FT_QIP1,
        FT_SCI,
        FT_IS7_INX,
        FT_LBR_COBOL,
        FT_RAW_LZW15V,
        FT_LSZ,
        FT_GOB,
        FT_GTU,
        FT_NOTETAB,
        FT_IZPACK,
        FT_SOLARIS_PKG,
        FT_HLB,
        FT_RID,
        FT_ROMPAQ,
        FT_FIZ,
        FT_MIZ,
        FT_GAS_HUFF,
        FT_IRWINPAC,
        FT_SECOND_NATURE,
        FT_COREL_LTEC,
        FT_EA_REFPACK,
        FT_FRONTPAGE_THEME,
        // ARC5 corpus wave 1.
        FT_CLAY,
        FT_ARCFS,
        FT_CMP_ARCHIVE,
        FT_BEOS_PACKAGE,
        // ARC5 corpus wave 2.
        FT_SCL,
        FT_COPYQM,
        FT_KBOOM,
        FT_EA_BIG,
        // ARC5 corpus wave 3.
        FT_FDI,
        FT_PCM,
        FT_POWERARC,
        FT_APRICOT,
        FT_CISO,
        FT_CLOOP,
        FT_AIX_BIGAF,
        FT_ROMFS,
        FT_CHIEFLZ,
        FT_HA,
        FT_CLP,
        FT_LIM,
        FT_AIN,
        FT_OBFUSCATED_ARCHIVE,
        FT_ULEAD,
        FT_TOPSPEED,
        FT_TWS,
        FT_WPK,
        FT_TIVOLI,
        FT_ZTC,
        FT_ZPAK,
        FT_WINTERSOFT,
        FT_ZCMP,
        FT_ZOOM,
        FT_XEDITPACK,
        FT_TRDOS,
        FT_TARNEXTSTEP,
        FT_TI99ARC,
        FT_ZFSF,
        FT_ZZZ,
        FT_TRCPAK,
        FT_ZAP,
        FT_ZZ,
        FT_CRU,
        FT_SFXGZIP,
        FT_TARX2,
        FT_SQX,
        FT_PAKLEO,
        FT_TPS,
        FT_TGCF,
        FT_ZXZIP,
        FT_IMP,
        FT_SFPACK,
        FT_VMARC,
        FT_TERSE,
        FT_VMDK,
        FT_PANORAMA,
        FT_VMSSAVESET,
        FT_ZIE,
        FT_TELEDISK,
        FT_TEACY,
        FT_X64,
        FT_CHIEFLZMULTI,
        FT_CFL,
        FT_TNEF,
        FT_QDA,
        FT_DPK,
        FT_DSL2,
        FT_ZLWB,
        FT_C64WRAPTOR,
        FT_VMSDATABASE,
        FT_TARX1,
        FT_VMSPCSI,
        FT_TRC,
        FT_XPAK,
        FT_HE_TLKB,
        FT_ORACLE_SQUEEZE,
        // Gentee installer self-extractor: a PE32 stub whose overlay carries one
        // adaptive-Huffman block chain.  Appended at the tail so persisted FT
        // identifiers do not move.
        FT_GENTEE,
        // The "-ZPAK" self-extracting installer.  Distinct from FT_IBM_ZPAK,
        // which is the bare container at offset 0, and from FT_ZPAK.
        FT_ZPAK_SFX,
        // Sydex's self-extracting DISK IMAGE ("WB" text stage + "SXD" image).
        // Not FT_MSDOS_COPYQM, which is the same vendor's TX help screens.
        FT_SYDEX_SFX,
        // LArc "PFX" self-extracting Atari ST program: a GEMDOS executable
        // whose TEXT segment ends in DE AD FA CE and whose DATA segment is one
        // level-0 "-lz5-" member with an unusable compressed-size field.
        FT_LARC_PFX,
        // PC-Install self-extracting installer: a PE32/NE setup stub whose
        // overlay carries the "[20/20]" container.  Distinct from
        // FT_PCINSTALL, which is the bare DISK1.BND volume whose record chain
        // starts at file offset 16.
        FT_PCINSTALL_SFX,
        // PTS BSA (".BSN") self-extractor: a DOS MZ stub with the complete BSA
        // container appended behind the declared executable image. Distinct from
        // FT_BSN, which is the bare container at offset 0.
        FT_BSNSFX,
        // WarpIN package (".wpi"), the OS/2 - eComStation - ArcaOS installer
        // archive: 0x214 header + one bzip2 install script + a package table +
        // a flat chain of 0x11d member records.  Plain container at offset 0.
        FT_WARPIN,
        // "Setup Specialist" TGCF self-extractor: a 16-bit NE stub with the
        // complete TGCF container appended at the NE overlay offset. Distinct
        // from FT_TGCF, which is the bare container at offset 0.
        FT_TGCFSFX,
        // InstallShield "ISSetupStream" payload block, carried INSIDE the data
        // of a PE32 Setup.exe or of the Binary.ISSetup.dll stream of an
        // InstallShield-authored MSI.  Distinct from FT_PE32_INSTALLSHIELD,
        // which is the launcher stub, and from FT_ISCAB, which is the separate
        // .cab data file the older engine ships beside setup.exe.
        FT_ISSETUPSTREAM,
        // Pantaray QSetup Installation Suite self-extractor: a PE32 setup
        // stub whose overlay carries two declared strings and then one
        // complete zlib member per installed file.  Appended at the tail so
        // persisted FT identifiers do not move.
        FT_QSETUP,
        // Eschalon Setup ARCV 2.00 self-extractor: an MZ/NE setup stub followed by a chain of complete ARCV 2.00 containers. Append at the TRUE tail of XBinary::FT in
        // F:\ownCloud\prepare\qt5\_mylibs\Formats\xbinary.h (currently after FT_QSETUP) so persisted FT identifiers do not move. No HANDLE_METHOD append is needed: the
        // reader reuses the existing HANDLE_METHOD_ARCV_LZHUF / HANDLE_METHOD_STORE / HANDLE_METHOD_ARCV_XOR_DELTA / HANDLE_METHOD_ARCV_XOR_DELTA_TRIAL /
        // HANDLE_METHOD_ARCV2_LZHUF_DELTA / HANDLE_METHOD_ARCV2_LZHUF_DELTA_TRIAL unchanged.
        FT_ARCV2SFX,
        // CreateInstall self-extractor, "instcrin" generation: a PE32 stub whose overlay opens with the compressed installer runtime (constant first eight bytes 61 57 41
        // 57 AE 40 60 1B), then a builder prelude, then a flat record chain. Distinct from FT_PE32_CREATEINSTALL / FT_PE64_CREATEINSTALL, which are the LATER
        // Gentee-engine builds with a .gentee section and a GEA container. Append at the tail of the FT enum (after FT_QSETUP) so persisted ids do not move.
        FT_CREATEINSTALL_SFX,
        // RTA container of the Pocket Soft RTPatch tooling: "KJd\0" plus a flat chain of length-prefixed records, each one complete RTPatch adaptive Huffman/LZSS stream.
        // The bare container at offset 0. Appended at the TRUE tail of the FT enum so persisted identifiers do not move.
        FT_RTA,
        // RTA self-extractor: a 16-bit DOS MZ stub with the complete RTA container appended at the MZ overlay offset. Distinct from FT_RTA, which is the bare container
        // at offset 0. Appended at the TRUE tail of the FT enum, immediately after FT_RTA, so persisted identifiers do not move.
        FT_RTASFX,
        // SBX "SpinnerBaker eXtractor" self-extracting archive / SBSETUP installer: a PE32 or NE stub whose overlay carries a bare chain of "SB1\0" member records that
        // closes on the last byte of the file. Appended at the tail so persisted FT identifiers do not move.
        FT_SBX_SFX,
        // ACE self-extractor: a 16-bit DOS MZ stub with the complete ACE container appended at the MZ
        // overlay offset, or the WinACE 32-bit stub that keeps the same container in its "ARCDATA"/"DATA"
        // PE resource. Distinct from FT_ACE, which is the bare container at offset 0. Appended at the
        // TRUE tail of the FT enum (Formats/xbinary.h) so persisted identifiers do not move.
        FT_ACESFX,
        // ChArc CHZ container (S.Chernivetsky / SP "Dialog", 1990): a flat "SChF" / "SChD" / "SChd"
        // record chain that ends on the last byte of the file, either bare as a ".chz" archive at offset
        // 0 or behind the 16-bit DOS "ChSFX (small)" self-extracting stub. ONE type covers both because
        // the container is byte-identical in the two shapes and the stub length is never assumed. Append
        // at the TRUE tail of the FT enum in Formats/xbinary.h so persisted FT identifiers do not move.
        FT_CHZ,
        // ej-technologies install4j/exe4j self-extracting launcher: a PE32 stub whose overlay opens with
        // the 0xE8E413D5 builder-variable table (first entry key 101), carries the ';'-terminated member
        // name list in variable key 2003, and stores each member as a quint32 size plus an optional zero
        // pad word plus data XORed with 0x88. Append at the TRUE tail of XBinary::FT in Formats/xbinary.h
        // so persisted FT identifiers do not move.
        FT_INSTALL4J_SFX,
        // Eschalon Setup 3 "EPSF" self-extractor: a 32-bit Delphi PE stub whose OVERLAY opens with an
        // 18-byte "EPSF" header, followed by the ARCV4-codec-packed installer runtime (SETUPMN.DLL), the
        // ARCV4-codec-packed setup script, and -- on the carriers that ship a product payload -- a
        // complete ARCV 4.00 container running to end of file. Distinct from FT_ARCV4 (the bare container
        // at offset 0) and unrelated to FT_EPFS_ARCHIVE (East Point Software, transposed tag). Append at
        // the TRUE tail of XBinary::FT in F:\ownCloud\prepare\qt5\_mylibs\Formats\xbinary.h so persisted
        // FT identifiers do not move. No HANDLE_METHOD append is needed: the reader reuses
        // HANDLE_METHOD_ARCV4_M2 and HANDLE_METHOD_STORE unchanged.
        FT_EPSF_SFX,
        // // ARNI self-extracting installer: a PE32 stub whose RCDATA resource - NOT its
        // // overlay - carries a flat chain of "ARNI" + decoded-size records closed by
        // // "ARNIARNI\r\n".  The mIRC setup stub is the only builder observed.  Appended
        // // at the TRUE tail of the enum so persisted FT identifiers do not move; the
        // // contiguous XStaticUnpacker ranges in XFormats::isStaticUnpacker() are NOT
        // // widened - FT_ARNI_SFX is listed there explicitly instead.
        FT_ARNI_SFX,
        // XBinary::FT, declared in _mylibs/Formats/xbinary.h. Append at the TRUE tail of the enum (as of
        // this measurement the tail entry is FT_ARNI_SFX) so persisted FT identifiers do not move. //
        // ARDI self-extracting DISKETTE IMAGE (Daniel F Valot, "ARDI   Version 4.31", built by
        // IMG2ARDI.EXE): a 16-bit MZ+NE DOS/OS-2 stub whose 0x33-byte BPB-shaped record header sits at
        // the end of the NE segment data and is followed by ONE raw DEFLATE stream carrying a short
        // tagged prologue plus a raw FAT12 diskette image; the file ends with the 51-byte
        // "ARDI-(C)1991-<year>-Daniel Valot" trailer. Distinct from FT_ARDI2_SFX: the two are the same
        // author's two CONCURRENT tools (their shared version counter interleaves - ARDI 2 is
        // 4.22/4.33/4.34, this is 4.31) and they share no tag, constant or field. No HANDLE_METHOD append
        // is needed: the reader reuses HANDLE_METHOD_DEFLATE unchanged.
        FT_ARDI1_SFX,
        // XBinary::FT, declared in _mylibs/Formats/xbinary.h. Append immediately after FT_ARDI1_SFX, at
        // the TRUE tail of the enum. // ARDI self-extracting INSTALLER ("Ardi installer Version
        // 4.33"/"4.34", "Ardi unpacker Version 4.22", Daniel F Valot): a 32-bit OS/2 LX stub followed by
        // a backward-linked chain of [quint32 tag][payload][quint32 length] blocks running to a 50-byte
        // "Copyright Daniel F Valot ... TSHTSH - 1991-<year> " trailer; members are header/data block
        // pairs (0x12345677 / 0x12345678) whose data is raw DEFLATE, and block 0x11221122 carries the
        // installer's destination directory. NOTE that the 50-byte trailer alone is the author's
        // copyright watermark and appears on his ordinary products too, so detection requires the trailer
        // AND a complete chain walk. Distinct from FT_ARDI1_SFX. No HANDLE_METHOD append is needed: the
        // reader reuses HANDLE_METHOD_DEFLATE unchanged.
        FT_ARDI2_SFX,
        // ESP "Extension Sort Packer" (GyikSoft & MikroLab, 1996-97): the "ESP>" container either bare as
        // a ".esp" archive at offset 0 or behind its 16-bit DOS ESP2EXE stub. ONE type covers both
        // because the container is byte-identical in the two shapes and the stub length is never assumed.
        // Append at the TRUE tail of XBinary::FT in Formats/xbinary.h so persisted FT identifiers do not
        // move. No HANDLE_METHOD append is needed: the reader materializes its members and publishes them
        // without an extent.
        FT_ESP,
        // Asymetrix ToolBook Setup self-extractor: a 16-bit Windows NE "appsetup" stub carrying a
        // complete Asymetrix disk-set volume whose directory offsets are container-relative, so the
        // located region parses exactly like a bare ".001" file. Distinct from FT_ASYMETRIX, which is
        // that bare volume at offset 0. Must go at the TRUE TAIL of the FT enum so persisted FT
        // identifiers do not move and the XStaticUnpacker contiguous range is not split.
        FT_ASYMETRIXSFX,
        // HP NewWave "<FC>LZW" compressed file; the ARC8 corpus and the reference tool both label this
        // family LZWD.  Appended at the TRUE tail so persisted ids do not move.  (At the time of writing
        // the tail entry is FT_ARDI2_SFX, but re-derive the tail at apply time - do not trust that name.)
        FT_LZWD,
        // "EDC Packed" container of the Novell DOS-era NetWare client disks: a chain of 41-byte
        // self-describing member headers, each followed by one NetWare pack stream (the codec
        // Algos/xnetwarepackdecoder.* already carries for FT_NETWARE_PACK). Distinct from
        // FT_NETWARE_PACK, which is the single-member "Packed File " container with no member-size field,
        // and from FT_NETWARE_PACK2, which is the tagged-chunk NWUNPACK container. Append at the TRUE
        // tail of the FT enum in _mylibs/Formats/xbinary.h (as of this measurement the tail entry is
        // FT_ARDI2_SFX) so persisted FT identifiers do not move. No HANDLE_METHOD append is needed: the
        // reader reuses HANDLE_METHOD_NETWARE_PACK unchanged, so xdecompress.cpp, xzip.cmake and xzip.pri
        // need no edit.
        FT_EDC_PACKED,
        // Logitech Compress (LGEXPAND): the DA FA single-file compressor on the Logitech MouseWare and
        // Logitech Scanner install media - an 8-byte header (magic, the character the file name's '~'
        // replaced, one unreported byte, quint32 plaintext length) followed by one PKWARE DCL Implode
        // stream. Appended at the TRUE tail of XBinary::FT so persisted FT identifiers do not move. No
        // HANDLE_METHOD append is needed: the reader reuses HANDLE_METHOD_PKWARE_DCL_IMPLODE unchanged.
        FT_LOGITECH_COMPRESS,
        // Nintendo Wii U8 archive (magic 55 AA 38 2D): the node-table + string-pool container used for
        // .arc/.app/opening.bnr payloads, optionally behind an IMD5 (0x20) or IMET (0x600/0x640) wrapper.
        // Members are stored; the reader reuses HANDLE_METHOD_STORE. Appended at the TRUE tail so
        // persisted FT identifiers do not move.
        FT_WII_U8,
        // Nintendo Wii WAD installable package (00 00 00 20 'Is'/'ib'): 0x40-aligned certificate chain,
        // ticket, TMD, AES-128-CBC encrypted contents and footer. Contents are materialised by the
        // reader (HANDLE_METHOD_ARCHIVE_STREAM) when a common key is supplied; metadata sections are
        // HANDLE_METHOD_STORE. Distinct from FT_DOOM_WAD (PC Doom IWAD/PWAD).
        FT_WII_WAD,
        // Nintendo LZ77 single-stream file: optional 'LZ77' tag, then the 0x10 (LZ10) or 0x11 (LZ11)
        // type byte and a 24-bit little-endian plaintext length. Decoded by
        // HANDLE_METHOD_NINTENDO_LZ10 / HANDLE_METHOD_NINTENDO_LZ11.
        FT_WII_LZ77,
        // Nintendo ASH0 compressed file ('ASH0'): two canonical Huffman trees (symbols, distances)
        // over an LZ stream, big-endian 32-bit word bit reader. Decoded by HANDLE_METHOD_ASH0.
        FT_ASH0,
        // Reading-pen AP4 audio container: a 00 01 NN 01 NN table of contents of 9-byte big-endian
        // (start, size, flag) records pointing at MP3 members, some XOR-obfuscated with a per-member
        // key derived from the first byte. Members are materialised by the reader
        // (HANDLE_METHOD_ARCHIVE_STREAM) because the XOR key varies per member.
        FT_AP4,
        // APPEND AT THE TRUE TAIL of XBinary::FT in _mylibs/Formats/xbinary.h, re-derived against the
        // tree as it stands at apply time (the tail has already moved once during this round:
        // FT_WII_U8/FT_WII_WAD/FT_WII_LZ77/FT_ASH0/FT_AP4 landed after my snapshot). Comment to carry
        // with it:
        // // SMS Installer distribution media: a 14-byte "SMSIPAK " header, a flat chain of 34-byte
        // // member records and a trailing volume index. Members are either stored or one PKWARE DCL
        // // Implode stream, so no HANDLE_METHOD append is needed - the reader reuses
        // // HANDLE_METHOD_STORE and HANDLE_METHOD_PKWARE_DCL_IMPLODE unchanged, and xdecompress.cpp,
        // // xzip.cmake and xzip.pri need no edit. Appended at the TRUE tail of XBinary::FT so
        // // persisted FT identifiers do not move.
        FT_SMSIPAK,
        // Appended immediately after FT_SMSIPAK at the true tail of XBinary::FT in
        // _mylibs/Formats/xbinary.h. Comment to carry with it:
        // // PSNcompress: the per-file wrapper of 3M's Post-it Software Notes setup - a 65-byte ASCII
        // // header (copyright literal, "0001", plaintext size as eight hex digits or "FFFFFFFF" when
        // // unknown) and one PKWARE DCL Implode stream. Reuses HANDLE_METHOD_PKWARE_DCL_IMPLODE.
        FT_PSN_COMPRESS,
        // UniExtract parity, Tier A batch A3a (game-engine containers).
        // NScripter archives (GARbro-documented layouts).  FT_NSCRIPTER_SAR is
        // NOT FT_SAR: that one is Streamline SAR, an LHA dialect.
        FT_NSCRIPTER_NSA,
        FT_NSCRIPTER_NS2,
        FT_NSCRIPTER_SAR,
        // RPG Maker XP/VX/VX Ace RGSSAD/RGSS2A/RGSS3A ("RGSSAD\0" + version 1 or 3).
        FT_RGSSAD,
        // RPG Maker MV per-file encrypted resource ("RPGMV\0\0\0" + 16-byte XOR key
        // from the game's data/System.json).
        FT_RPGMV_RESOURCE,
        // Ren'Py RPA-2.0/3.0/3.2 (zlib-compressed pickle index).
        FT_RENPY_RPA,
        // UniExtract parity plan, batch A2 (disk images): appended at the
        // true tail so persisted identifiers do not move.
        FT_ANDROID_BOOT,
        FT_NERO_NRG,
        FT_ECM,
        // Append at the TRUE TAIL of the FT enum, after FT_AP4, so persisted ids do not move. Preceding
        // comment to carry: "Beame & Whiteside BW-Connect distribution file: magic-less chain of 22-byte
        // records (tag 0x01, 12-byte 8.3 name, DOS date/time, packed size) each followed by a PKWARE DCL
        // implode stream; the chain tiles the file exactly to EOF."
        FT_BWF,
        // Append immediately after FT_BWF, still at the TRUE TAIL of the FT enum. Preceding comment to
        // carry: "McAfee / Network Associates 'BWCF' distribution set (*.SET): 0x56-byte header then
        // version-1 fixed-name or version-2 'MFTS' records; members are stored or plain Yoshizaki LZHUF
        // (HANDLE_METHOD_BWCF_LZHUF). Unrelated to FT_BWF."
        FT_BWCF,
        // // DMA packed file (".PK$"): the single-file compressor Dynamic Microprocessor Associates
        // shipped its
        // // DOS pcANYWHERE install diskettes with - a 0x22-byte header (magic 'dm' 10 11, a 14-byte
        // name, the
        // // plaintext length, a DOS date/time pair, the tag "PAKPAK" and a version word) followed by one
        // PKWARE
        // // DCL Implode stream. Appended at the TRUE tail of XBinary::FT so persisted FT identifiers do
        // not move.
        // // No HANDLE_METHOD append is needed: the reader reuses HANDLE_METHOD_PKWARE_DCL_IMPLODE
        // unchanged.
        // // NOT the same as the existing FT_DMA, which is an audio/executable type; the two tokens are
        // distinct.
        // // (At the time of writing the tail entry is FT_LOGITECH_COMPRESS - re-derive the tail at apply
        // time.)
        FT_DMA_PACK,
        // // "GENIUS LIBRARY" (".GPL"): the part-library container of the Genius CAD/CAM products - a
        // 0x20-byte
        // // header, then a flat chain of 0x36-byte member records each followed by its name and its
        // data. A
        // // member is either stored or a CHAIN of length-prefixed PKWARE DCL Implode blocks, which is
        // what
        // // HANDLE_METHOD_GENIUS_BLOCKS names. Appended at the TRUE tail so persisted FT identifiers do
        // not move.
        FT_GENIUS_LIBRARY,
        // Softronics "Compressed File" Version 2.00 single-member container (Softronics Softerm / TSU
        // distribution disks).  Fixed 40-byte banner at offset 2; the quint8 at offset 0 is the data
        // offset and must equal 0x2e + strlen(name) + 9 AND, added to the stored compressed size, the
        // file size.  Append at the TRUE tail of XBinary::FT so persisted FT identifiers do not move.
        // The reader reuses HANDLE_METHOD_SOFTRONICS_LZW.
        FT_SOFTRONICS,
        // Floppy disk images the scan engine opens: a raw FAT12/FAT16 image (Atari ST .st, MSX and
        // PC .img/.ima; XFATImage) and an Atari MSA image (Magic Shadow Archiver, per-track RLE;
        // XMSA).  Appended at the TRUE tail of XBinary::FT so persisted FT identifiers do not move.
        // Members are stored (HANDLE_METHOD_STORE) or index-paired archive-stream records.
        FT_FAT,
        FT_MSA,
    };

    enum INDATA_MODE {
        INDATA_MODE_UNKNOWN = 0,
        INDATA_MODE_FILE,
        INDATA_MODE_DEVICE,
    };

    struct INDATA {
        INDATA_MODE inDataMode = INDATA_MODE_UNKNOWN;
        QString sFileName;
        QIODevice *pDevice = nullptr;
        FT fileType = FT_UNKNOWN;
        bool bIsImage = false;
        XADDR nModuleAddress = (XADDR)-1;
    };

    enum MODE {
        MODE_UNKNOWN = 0,
        MODE_DATA,  // Raw data
        MODE_BIT,   // 1/0
        MODE_8,
        MODE_16,
        MODE_16SEG,
        MODE_32,
        MODE_64,
        MODE_128,
        MODE_256,
        MODE_FREG
        // TODO more
    };

    enum ARCH {
        ARCH_UNKNOWN = 0,
        ARCH_8086,
        ARCH_X86_32,
        ARCH_X86_64
    };

    enum DMFAMILY {
        DMFAMILY_UNKNOWN,
        DMFAMILY_X86,
        DMFAMILY_ARM,
        DMFAMILY_ARM64,
        DMFAMILY_MIPS,
        DMFAMILY_PPC,
        DMFAMILY_SPARC,
        DMFAMILY_SYSZ,
        DMFAMILY_XCORE,
        DMFAMILY_M68K,
        DMFAMILY_M68OK,
        DMFAMILY_RISCV,
        DMFAMILY_EVM,
        DMFAMILY_MOS65XX,
        DMFAMILY_WASM,
        DMFAMILY_BPF,
        DMFAMILY_CUSTOM,
        DMFAMILY_CUSTOM_MACH_REBASE,
        DMFAMILY_CUSTOM_MACH_BIND,
        DMFAMILY_CUSTOM_MACH_EXPORT,
        DMFAMILY_CUSTOM_7ZIP,
    };

    enum DM {
        DM_UNKNOWN = 0,
        DM_DATA,
        DM_8086,
        DM_X86_32,
        DM_X86_64,
        DM_ARM_LE,
        DM_ARM_BE,
        DM_AARCH64_LE,
        DM_AARCH64_BE,
        DM_CORTEXM,
        DM_THUMB_LE,
        DM_THUMB_BE,
        DM_MIPS_LE,
        DM_MIPS_BE,
        DM_MIPS64_LE,
        DM_MIPS64_BE,
        DM_PPC_LE,
        DM_PPC_BE,
        DM_PPC64_LE,
        DM_PPC64_BE,
        DM_SPARC,
        DM_SPARCV9,
        DM_S390X,
        DM_XCORE,
        DM_M68K,
        DM_M68K00,
        DM_M68K10,
        DM_M68K20,
        DM_M68K30,
        DM_M68K40,
        DM_M68K60,
        DM_TMS320C64X,
        DM_M6800,
        DM_M6801,
        DM_M6805,
        DM_M6808,
        DM_M6809,
        DM_M6811,
        DM_CPU12,
        DM_HD6301,
        DM_HD6309,
        DM_HCS08,
        DM_EVM,
        DM_RISKV32,
        DM_RISKV64,
        DM_RISKVC,
        DM_MOS65XX,
        DM_WASM,
        DM_BPF_LE,
        DM_BPF_BE,
        DM_CUSTOM,
        DM_CUSTOM_MACH_REBASE,
        DM_CUSTOM_MACH_BIND,
        DM_CUSTOM_MACH_WEAK,
        DM_CUSTOM_MACH_EXPORT,
        DM_CUSTOM_7ZIP_PROPERTIES,
        DM_ALL
    };

    enum SYNTAX {
        SYNTAX_DEFAULT = 0,
        SYNTAX_INTEL,
        SYNTAX_AMD,
        SYNTAX_ARM,
        SYNTAX_ATT,
        SYNTAX_MASM,
        SYNTAX_MOTOROLA,
        SYNTAX_MIPS
    };

    enum TYPE {
        TYPE_UNKNOWN = 0,
        // TODO more
    };

    enum OSNAME {
        OSNAME_UNKNOWN = 0,
        OSNAME_MULTIPLATFORM,
        OSNAME_AIX,
        OSNAME_ALPINELINUX,
        OSNAME_AMIGA,
        OSNAME_ANDROID,
        OSNAME_AROS,
        OSNAME_ASPLINUX,
        OSNAME_ATARIST,
        OSNAME_BORLANDOSSERVICES,
        OSNAME_BRIDGEOS,
        OSNAME_DEBIANLINUX,
        OSNAME_FENIXOS,
        OSNAME_FREEBSD,
        OSNAME_GENTOOLINUX,
        OSNAME_HANCOMLINUX,
        OSNAME_HPUX,
        OSNAME_IOS,
        OSNAME_IPADOS,
        OSNAME_IPHONEOS,
        OSNAME_IRIX,
        OSNAME_LINUX,
        OSNAME_MACOS,
        OSNAME_MAC_OS,
        OSNAME_MAC_OS_X,
        OSNAME_MANDRAKELINUX,
        OSNAME_MCLINUX,
        OSNAME_MINIX,
        OSNAME_MODESTO,
        OSNAME_MSDOS,
        OSNAME_FREEDOS,
        OSNAME_NETBSD,
        OSNAME_NSK,
        OSNAME_OPENBSD,
        OSNAME_OPENVMS,
        OSNAME_OPENVOS,
        OSNAME_OS2,
        OSNAME_OS_X,
        OSNAME_POSIX,
        OSNAME_QNX,
        OSNAME_REDHATLINUX,
        OSNAME_SOLARIS,
        OSNAME_STARTOSLINUX,
        OSNAME_SUNOS,
        OSNAME_SUSELINUX,
        OSNAME_SYLLABLE,
        OSNAME_TRU64,
        OSNAME_TURBOLINUX,
        OSNAME_TVOS,
        OSNAME_UBUNTULINUX,
        OSNAME_UEFI,
        OSNAME_UNIX,
        OSNAME_VINELINUX,
        OSNAME_WATCHOS,
        OSNAME_REACTOS,
        OSNAME_WINDOWS,
        OSNAME_WINDOWSCE,
        OSNAME_WINDOWSPHONE,
        OSNAME_WINDRIVERLINUX,
        OSNAME_XBOX,
        OSNAME_PLAYSTATION,
        OSNAME_JVM,
        OSNAME_MACCATALYST,
        OSNAME_MACDRIVERKIT,
        OSNAME_MACFIRMWARE,
        OSNAME_SEPOS,
        OSNAME_CHROMEOS,
        OSNAME_NINTENDOSWITCH,
        OSNAME_WEBOS,
        OSNAME_HARMONYOS,
        OSNAME_ARCHLINUX
        // TODO more
    };

    enum ENDIAN {
        ENDIAN_UNKNOWN = 0,
        ENDIAN_LITTLE,
        ENDIAN_BIG
    };

    struct FILEFORMATINFO {
        bool bIsValid;
        qint64 nSize;
        FT fileType;
        QString sExt;
        QString sVersion;
        QString sInfo;
        QString sType;
        ENDIAN endian;
        QString sMIME;
        MODE mode;
        QString sArch;
        OSNAME osName;
        QString sOsVersion;
        QString sOsBuild;
        bool bIsVM;
        bool bIsEncrypted;
        QString sCompresionMethod;
    };

    struct _MEMORY_MAP {
        XADDR nModuleAddress;
        bool bIsImage;  // TODO fill
        qint64 nImageSize;
        qint64 nBinarySize;
        XADDR nEntryPointAddress;
        qint64 nCodeBase;         // For MSDOS
        qint64 nStartLoadOffset;  // For MSDOS
        FT fileType;
        MODE mode;
        ENDIAN endian;
        QString sArch;
        QString sType;
        QList<_MEMORY_RECORD> listRecords;
    };

    enum SYMBOL_TYPE {
        SYMBOL_TYPE_UNKNOWN,
        SYMBOL_TYPE_EXPORT = 0x00000001,
        SYMBOL_TYPE_IMPORT = 0x00000002,
        SYMBOL_TYPE_LABEL = 0x00000004,  // DATA
        SYMBOL_TYPE_ANSISTRING = 0x00000008,
        SYMBOL_TYPE_UNICODESTRING = 0x00000010,
        SYMBOL_TYPE_ALL = 0xFFFFFFFF
    };

    struct SYMBOL_RECORD {
        XADDR nAddress;
        qint64 nSize;
        XADDR nModuleAddress;
        SYMBOL_TYPE symbolType;
        qint32 nOrdinal;  // For Windows OS;
        QString sName;
        QString sFunction;
    };

    struct XIMPORT_STRUCT {
        qint64 nOffset;
        qint64 nSize;
        XADDR nAddress;
        QString sLibrary;
        QString sFunction;
        qint32 nOrdinal;
    };

    struct XEXPORT_STRUCT {
        qint64 nOffset;
        qint64 nSize;
        XADDR nAddress;
        QString sFunction;
        qint32 nOrdinal;
    };

    struct XSYMBOL_STRUCT {
        qint64 nOffset;
        qint64 nSize;
        XADDR nAddress;
        QString sName;
        SYMBOL_TYPE symbolType;
    };

    struct XRESOURCE_STRUCT {
        qint64 nOffset;
        qint64 nSize;
        XADDR nAddress;
        QString sName;
        quint32 nType;
        quint32 nID;
    };

    enum XMETADATA_ID {
        XMETADATA_ID_UNKNOWN = 0,
        XMETADATA_ID_UUID,
        XMETADATA_ID_DATETIME_CREATED,
        XMETADATA_ID_MODIFICATED,
        XMETADATA_ID_DATETIME_ACCESSED,
        XMETADATA_ID_TITLE,
        XMETADATA_ID_AUTHOR,
        XMETADATA_ID_SUBJECT,
        XMETADATA_ID_KEYWORDS,
        XMETADATA_ID_CREATOR,
        XMETADATA_ID_PRODUCER,
        XMETADATA_ID_ARTIST,
        XMETADATA_ID_ALBUM,
        XMETADATA_ID_GENRE,
        XMETADATA_ID_TRACK_NUMBER,
        XMETADATA_ID_TRACK_COUNT,
        XMETADATA_ID_DURATION,
        XMETADATA_ID_BITRATE,
        XMETADATA_ID_SAMPLE_RATE,
        XMETADATA_ID_CHANNELS,
        XMETADATA_ID_CODEC,
        XMETADATA_ID_FRAME_WIDTH,
        XMETADATA_ID_FRAME_HEIGHT,
        XMETADATA_ID_FRAME_COUNT,
        XMETADATA_ID_FRAME_RATE,
        XMETADATA_ID_BIT_DEPTH,
        XMETADATA_ID_COLOR_TYPE,
        XMETADATA_ID_COLOR_SPACE,
        XMETADATA_ID_COMMENTS,
        XMETADATA_ID_COMPANY_NAME,
        XMETADATA_ID_FILE_DESCRIPTION,
        XMETADATA_ID_FILE_VERSION,
        XMETADATA_ID_INTERNAL_NAME,
        XMETADATA_ID_LEGAL_COPYRIGHT,
        XMETADATA_ID_LEGAL_TRADEMARKS,
        XMETADATA_ID_ORIGINAL_FILENAME,
        XMETADATA_ID_PRIVATE_BUILD,
        XMETADATA_ID_PRODUCT_NAME,
        XMETADATA_ID_PRODUCT_VERSION,
        XMETADATA_ID_SPECIAL_BUILD,
        XMETADATA_ID_TRANSLATION
    };

    struct XMETADATA_STRUCT {
        qint64 nOffset;
        qint64 nSize;
        XADDR nAddress;
        XMETADATA_ID id;
        QString sName;
        QVariant varValue;
    };

    enum HASH {
        HASH_MD4 = 0,
        HASH_MD5,
        HASH_SHA1,
#ifndef QT_CRYPTOGRAPHICHASH_ONLY_SHA1
#if (QT_VERSION_MAJOR > 4)
        HASH_SHA224,
        HASH_SHA256,
        HASH_SHA384,
        HASH_SHA512,
#endif
        // TODO Check more
        // TODO Check Qt versions!
//        HASH_KECCAK_224,
//        HASH_KECCAK_256,
//        HASH_KECCAK_384,
//        HASH_KECCAK_512
#endif
    };

    enum VT {
        VT_UNKNOWN = 0,
        VT_STRING,
        VT_HEX,
        VT_DATETIME,
        VT_A,
        VT_A_I,
        VT_U,
        VT_U_I,
        VT_UTF8,
        VT_UTF8_I,
        VT_SIGNATURE,
        VT_VALUE,
        VT_BIT,
        VT_BYTE,
        VT_WORD,
        VT_DWORD,
        VT_QWORD,
        VT_128,
        VT_256,
        VT_FPEG,
        VT_CHAR,
        VT_UCHAR,
        VT_SHORT,
        VT_USHORT,
        VT_INT,
        VT_UINT,
        VT_INT8,
        VT_INT16,
        VT_INT32,
        VT_INT64,
        VT_UINT8,
        VT_UINT16,
        VT_UINT32,
        VT_UINT64,
        VT_DOUBLE,
        VT_FLOAT,
        VT_ANSI,
        VT_CHAR_ARRAY,
        VT_BYTE_ARRAY,
        VT_WORD_ARRAY,
        VT_DWORD_ARRAY,
        VT_PACKEDNUMBER,
        VT_ULEB128,
        VT_UTF32,
        // TODO pascal strings(A/U)
    };

    enum CODEPAGE {
        CODEPAGE_ASCII = 0,
        CODEPAGE_WINDOWS_874 = 874,
        CODEPAGE_WINDOWS_1250 = 1250,
        CODEPAGE_WINDOWS_1251 = 1251,
        CODEPAGE_WINDOWS_1252 = 1252,
        CODEPAGE_WINDOWS_1253 = 1253,
        CODEPAGE_WINDOWS_1254 = 1254,
        CODEPAGE_WINDOWS_1255 = 1255,
        CODEPAGE_WINDOWS_1256 = 1256,
        CODEPAGE_WINDOWS_1257 = 1257,
        CODEPAGE_WINDOWS_1258 = 1258,
    };

    enum XFRECORD_FLAG {
        XFRECORD_FLAG_NONE = 0,
        XFRECORD_FLAG_SIZE = 0x00000001,
        XFRECORD_FLAG_OFFSET = 0x00000002,
        XFRECORD_FLAG_RELATIVE_OFFSET = 0x00000004,
        XFRECORD_FLAG_ADDRESS = 0x00000008,
        XFRECORD_FLAG_RELATIVE_ADDRESS = 0x00000010,
        XFRECORD_FLAG_VERSION_MAJOR = 0x00000020,
        XFRECORD_FLAG_VERSION_MINOR = 0x00000040,
        XFRECORD_FLAG_VERSION_PATCH = 0x00000080,
        XFRECORD_FLAG_VERSION_BUILD = 0x00000100,
        XFRECORD_FLAG_VERSION = 0x00000200,
        XFRECORD_FLAG_VERSION_DIVMOD = 0x00000400,
        XFRECORD_FLAG_DATETIME = 0x00001000,
        XFRECORD_FLAG_DATE = 0x00002000,
        XFRECORD_FLAG_TIME = 0x00004000,
        XFRECORD_FLAG_DOSDATE = 0x00008000,
        XFRECORD_FLAG_DOSTIME = 0x00010000,
        XFRECORD_FLAG_UNIXTIME = 0x00020000,
        XFRECORD_FLAG_FILETIME = 0x00040000,
        XFRECORD_FLAG_COUNT = 0x00080000,
        XFRECORD_FLAG_RELATIVE_ADDRESS_STRING = 0x00100000,
        XFRECORD_FLAG_OFFSET_MUTF8STRING = 0x00200000,  // offset points to ULEB128-length-prefixed MUTF-8 string
        XFRECORD_FLAG_STRING_POOL_IDX = 0x00400000,     // index into a string pool (nStringPoolOffset, nStringPoolSize)
        XFRECORD_FLAG_LE = 0x20000000,
        XFRECORD_FLAG_BE = 0x40000000,
    };

    struct XFRECORD {
        QString sName;
        qint32 nOffset;  // From start
        qint32 nSize;
        quint64 nFlags;
        VT valueType;
        // qint64 nStringPoolOffset = 0;  // For XFRECORD_FLAG_STRING_POOL_IDX: file offset of string_ids array
        // qint32 nStringPoolSize = 0;    // For XFRECORD_FLAG_STRING_POOL_IDX: number of entries in the pool
    };

    struct XFIXEDFIELD {
        const char *pszName;
        qint32 nOffset;  // From start
        qint32 nSize;
        quint64 nFlags;
        VT valueType;
    };

    static QList<XFRECORD> XFIXEDFIELD_toXFRecords(const XFIXEDFIELD *pRecords, qint32 nRecordsSize);

    enum XFTYPE {
        XFTYPE_UNKNOWN = 0,
        XFTYPE_HEADER,
        XFTYPE_TABLE,
        XFTYPE_COMMAND
    };

    enum XFDATASTTYPE {
        XFDATASTYPE_UNKNOWN = 0,
        XFDATASTYPE_LIST,
        XFDATASTYPE_FLAGS
    };

    struct XFDATAST {
        qint32 nFieldIndex;  // Index in XFRECORD
        quint64 nMask;
        XFDATASTTYPE xfDataStType;
        XBinary::XIDSTRING *pRecords;
        qint32 nRecordsSize;
        QString sName;
    };

    struct XFCOLUMN {
        QString sName;
        QList<QString> listValues;
    };

    struct XFHEADER {
        QString sTag;
        QString sParentTag;  // empty if no parent
        FT fileType;
        STRUCTID structID;
        XLOC xLoc;
        qint64 nSize;  // Optional
        XFTYPE xfType;
        bool bIsParentNeeded;           // if we need parent struct to calculate the header right way
        QList<XFRECORD> listFields;     // For XFTYPE_HEADER, for fixed XFTYPE_TABLE
        QList<XFDATAST> listDataSt;     // For XFTYPE_HEADER, for fixed XFTYPE_TABLE
        QList<XADDR> listRowLocations;  // For XFTYPE_TABLE
        QList<QString> listRowNames;    // For XFTYPE_TABLE, optional names for rows
        QList<XFCOLUMN> listExtraColumns;
    };

    struct XFSTRUCT {
        QString sParent;
        _MEMORY_MAP *pMemoryMap;
        FT fileType;
        quint32 nStructID;
        XLOC xLoc;
        qint64 nSize;  // Optional, if 0 => calculate by parent struct
        XFTYPE xfType;
        bool bIsParent;
        qint32 nCount;
    };

    struct MS_RECORD {
        // VT_U nInfo value for a little-endian prefix cut before a surrogate pair.
        enum { UTF16LE_PREFIX = 0x8000 };

        XADDR nRelOffset;
        qint16 nRegionIndex;
        quint16 nValueType;
        quint16 nSize;  // Size in source bytes (including string records).
        quint16 nInfo;
        QString sValue;
    };

    struct OPCODE {
        XADDR nAddress;
        qint64 nSize;
        QString sName;
    };

    struct MEMORY_REPLACE  // For debuggers&breakpoints
    {
        XADDR nAddress;
        qint64 nOffset;
        qint64 nSize;
        QByteArray baOriginal;
    };

    struct XVARIANT {
        VT varType;
        bool bIsBigEndian;
        QVariant var;
    };

    enum HLTYPE {
        HLTYPE_UNKNOWN = 0,
        HLTYPE_TOTAL,
        HLTYPE_NATIVEREGIONS,
        HLTYPE_NATIVESUBREGIONS,
        HLTYPE_DATA
    };

    static FPART findParentFPart(const QList<FPART> &listFParts, const FPART &fPart);

    struct PDRECORD {
        // Numeric fields remain directly readable for source compatibility, but
        // are atomic so legacy polling code does not race worker updates.  Use a
        // PDSTRUCT snapshot whenever the fields and sStatus must be coherent.
        QAtomicInteger<qint64> nCurrent;
        QAtomicInteger<qint64> nTotal;
        QString sStatus;
        //        bool bSuccess;
        //        bool bFinished;
        QAtomicInteger<bool> bIsValid;
    };

    const static qint32 N_NUMBER_PDRECORDS = 5;

    typedef void (*PDSTRUCT_CALLBACK)(void *pUserData, PDSTRUCT *pPdStruct);

    struct PDSTRUCT_CALLBACK_STATE;

    // Opaque callback registration whose external state can outlive PDSTRUCT.
    struct PDCALLBACKSUBSCRIPTION {
        QSharedPointer<PDSTRUCT_CALLBACK_STATE> _state;
        quint64 _token = 0;

        bool isValid() const
        {
            return !_state.isNull() && (_token != 0);
        }
    };

    // Retains only the callback/liveness control block, never the PDSTRUCT
    // object itself.  Code that can invoke a user callback must stop touching
    // the raw PDSTRUCT as soon as this token reports that its owner died.
    struct PDSTRUCTLIFETIME {
        QSharedPointer<PDSTRUCT_CALLBACK_STATE> _state;

        bool isValid() const
        {
            return !_state.isNull();
        }
    };

    struct PDSTRUCT {
        PDSTRUCT();
        PDSTRUCT(const PDSTRUCT &other);
        PDSTRUCT &operator=(const PDSTRUCT &other);
        ~PDSTRUCT();

        PDRECORD _pdRecord[N_NUMBER_PDRECORDS];
        QAtomicInteger<bool> bIsStop;
        QAtomicInteger<quint64> nFinished;
        //        bool bIsDisable;
        //        QString sStatus;
        //        bool bErrors;
        //        bool bSuccess; // TODO important
        QString sInfoString;
        QString sErrorString;
        QAtomicInteger<bool> bForceStop;  // TODO !!!
        // Absolute monotonic QDeadlineTimer timestamp in nanoseconds.
        //  0: no caller policy (a probing API may install its default)
        // -1: explicitly disabled
        // >0: active deadline
        QAtomicInteger<qint64> nDeadlineNSecs;
        QAtomicInteger<bool> bDeadlineExpired;
        QAtomicInteger<qint32> nBufferSize;      // 0 => 0x4000
        QAtomicInteger<qint32> nFileBufferSize;  // 0 => 0x10000
        PDSTRUCT_CALLBACK pCallback;
        void *pCallbackUserData;
        QAtomicInteger<qint64> nLastCallbackTime;

        // Protects compound progress records and the QString state.  The
        // atomic fields preserve common direct polling syntax, but changing
        // their scalar types and adding synchronization is an ABI-major change.
        // Writers should use the helper API and cross-thread readers should use
        // getPdStructSnapshot().
        mutable QMutex _pdMutex;
        QSharedPointer<PDSTRUCT_CALLBACK_STATE> _pdCallbackState;
    };

    enum DHT {
        DHT_UNKNOWN = 0,
        DHT_HEADER,
        DHT_TABLE,
        DHT_DATA
    };

    struct DSID {
        FT fileType;
        quint32 nID;
        QString sGUID;
    };

    struct KeyValueItem {
        QString key;
        QVariant value;
    };

    enum DRF {
        DRF_UNKNOWN = 0,
        DRF_SIZE = 0x00000001,
        DRF_COUNT = 0x00000002,
        DRF_ADDRESS = 0x00000004,
        DRF_OFFSET = 0x00000008,
        DRF_VERSION = 0x00000010,
        DRF_VOLATILE = 0x00000020,
    };

    enum VL_TYPE {
        VL_TYPE_UNKNOWN = 0,
        VL_TYPE_LIST,
        VL_TYPE_FLAGS
    };

    struct DATAVALUESET {
        quint64 nMask;
        VL_TYPE vlType;
        QMap<quint64, QString> mapValues;
    };

    struct DATA_RECORD {
        qint32 nRelOffset;
        qint32 nSize;
        QString sName;
        VT valType;
        ENDIAN endian;
        quint32 nFlags;
        QList<DATAVALUESET> listDataValueSets;
    };

    enum DHMODE {
        DHMODE_UNKNOWN = 0,
        DHMODE_HEADER,
        DHMODE_TABLE,
        DHMODE_HEX
    };

    // struct DATA_HEADER {
    //     DSID dsID;
    //     DSID dsID_parent;
    //     QString sName;
    //     LT locType;
    //     XADDR nLocation;
    //     qint64 nSize;
    //     qint32 nCount;
    //     DHMODE dhMode;
    //     QList<DATA_RECORD> listRecords;
    // };

    // static DATA_HEADER _searchDataHeaderByGuid(const QString &sGUID, const QList<DATA_HEADER> &listDataHeaders);
    // static DATA_HEADER _searchDataHeaderById(FT fileType, quint32 nID, const QList<DATA_HEADER> &listDataHeaders);

    DATA_RECORD getDataRecord(qint64 nRelOffset, qint64 nSize, const QString &sName, VT valType, quint32 nFlags, ENDIAN endian);
    DATA_RECORD getDataRecordDV(qint64 nRelOffset, qint64 nSize, const QString &sName, VT valType, quint32 nFlags, ENDIAN endian, QMap<quint64, QString> mapValues,
                                VL_TYPE vlType);

    virtual QString structIDToString(quint32 nID);
    virtual QString structIDToFtString(quint32 nID);
    virtual quint32 ftStringToStructID(const QString &sFtString);

    // struct DATA_HEADERS_OPTIONS {
    //     _MEMORY_MAP *pMemoryMap;
    //     DSID dsID_parent;
    //     FT fileType;
    //     quint32 nID;
    //     LT locType;
    //     XADDR nLocation;
    //     bool bChildren;
    //     DHMODE dhMode;
    //     qint64 nSize;
    //     qint32 nCount;
    // };

    // DSID _addDefaultHeaders(QList<DATA_HEADER> *pListHeaders, PDSTRUCT *pPdStruct);

    // virtual QList<DATA_HEADER> getDataHeaders(const DATA_HEADERS_OPTIONS &dataHeadersOptions, PDSTRUCT *pPdStruct);

    QList<XFHEADER> _getXFHeaders(PDSTRUCT *pPdStruct = nullptr);
    virtual QList<XFHEADER> getXFHeaders(const XFSTRUCT &xfStruct, PDSTRUCT *pPdStruct);
    virtual QList<XFRECORD> getXFRecords(FT fileType, quint32 nStructID, const XLOC &xLoc);
    virtual QList<QVariant> getXFRecordValues(const QList<XFRECORD> &listXFRecords, const XLOC &xLoc);

    static QString xfHeaderToTag(const XFHEADER &xfHeader, const QString &sStructName, const QString &sParentTag);
    static QString xfHeaderToString(const XFHEADER &xfHeader, const QString &sStructName, const QString &sParentString);

    // DATA_HEADER _initDataHeader(const DATA_HEADERS_OPTIONS &dataHeadersOptions, const QString &sName);
    // DATA_HEADER _dataHeaderHex(const DATA_HEADERS_OPTIONS &dataHeadersOptions, const QString &sName, const DSID &dsID_parent, quint32 nID, qint64 nOffset, qint64
    // nSize);

    // struct DATA_RECORDS_OPTIONS {
    //     _MEMORY_MAP *pMemoryMap;
    //     DATA_HEADER dataHeaderFirst;
    // };

    struct DATA_RECORD_ROW {
        LT locType;
        XADDR nLocation;
        qint64 nSize;
        QList<QVariant> listValues;
    };

    // qint32 getDataRecordValues(const DATA_RECORDS_OPTIONS &dataRecordsOptions, QList<DATA_RECORD_ROW> *pListDataRecords, QList<QString> *pListTitles,
    //                            PDSTRUCT *pPdStruct);

    // static QList<QString> getDataRecordComments(const DATA_RECORDS_OPTIONS &dataRecordsOptions, const DATA_RECORD_ROW &dataRecordRow, PDSTRUCT *pPdStruct);

    // virtual QList<QString> getTableTitles(const DATA_RECORDS_OPTIONS &dataRecordsOptions);

    struct TABLE_LIST {
        QList<OFFSETSIZE> listOffsetsSizes;
    };

    // virtual bool readTableInit(const DATA_RECORDS_OPTIONS &dataRecordsOptions, void **ppUserData, PDSTRUCT *pPdStruct);
    // virtual qint32 readTableRow(qint32 nRow, LT locType, XADDR nLocation, const DATA_RECORDS_OPTIONS &dataRecordsOptions, QList<DATA_RECORD_ROW> *pListDataRecords,
    //                             void *pUserData, PDSTRUCT *pPdStruct);
    // virtual void readTableFinalize(const DATA_RECORDS_OPTIONS &dataRecordsOptions, void *pUserData, PDSTRUCT *pPdStruct);

    bool _isFlagPresentInRecords(const QList<DATA_RECORD> *pListRecords, quint32 nFlag);

    virtual QString getCompressMethodString();

    static QString handleMethodToString(HANDLE_METHOD handleMethod);
    static QString handleMethodToFtString(HANDLE_METHOD handleMethod);
    static HANDLE_METHOD ftStringToHandleMethod(const QString &sString);

    enum ST {
        ST_COMPAREBYTES = 0,
        ST_NOTNULL,
        ST_ANSI,
        ST_NOTANSI,
        ST_NOTANSIANDNULL,
        ST_ANSINUMBER,
        ST_FINDBYTES,
        ST_SKIP,
        ST_RELOFFSET,
        ST_ADDRESS
    };

    struct SIGNATURE_RECORD {
        XADDR nBaseAddress;
        ST st;
        QByteArray baData;
        quint32 nSizeOfAddr;
        qint64 nFindDelta;
        qint32 nWindowSize;
    };

    explicit XBinary(QIODevice *pDevice = nullptr, bool bIsImage = false,
                     XADDR nModuleAddress = -1);  // mb TODO parent for signals/slot
    XBinary(const QString &sFileName);
    ~XBinary();

    void setData(QIODevice *pDevice = nullptr, bool bIsImage = false, XADDR nModuleAddress = -1);
    void setDevice(QIODevice *pDevice);
    void setReadWriteMutex(QMutex *pReadWriteMutex);

    void setFileName(const QString &sFileName);

    qint64 safeReadData(QIODevice *pDevice, qint64 nPos, char *pData, qint64 nMaxLen, PDSTRUCT *pPdStruct);
    qint64 safeWriteData(QIODevice *pDevice, qint64 nPos, const char *pData, qint64 nLen, PDSTRUCT *pPdStruct);

    qint64 _readDataSimple(QIODevice *pDevice, qint64 nPos, char *pData, qint64 nMaxLen);
    QByteArray _readDataSimple(QIODevice *pDevice, qint64 nPos, qint64 nSize);
    qint64 _writeDataSimple(QIODevice *pDevice, qint64 nPos, const char *pData, qint64 nLen);

    qint64 getSize();
    static qint64 getSize(QIODevice *pDevice);
    static qint64 getSize(const QString &sFileName);

    void setMode(MODE mode);

    void setType(qint32 nType);

    QString getTypeAsString();

    void setFileType(FT fileType);

    static QString modeIdToString(MODE mode);
    static QString endianToString(ENDIAN endian);
    static QString codepageIdToString(quint32 nCodepage);
    static QList<XBinary::CODEPAGE> getCodepagesList();

    void setArch(const QString &sArch);

    static QString getFileFormatString(const FILEFORMATINFO *pFileFormatInfo);
    static QString getFileFormatInfoString(const FILEFORMATINFO *pFileFormatInfo);
    static OSNAME getOsName(const FILEFORMATINFO *pFileFormatInfo);

    static QString getOperationSystemInfoString(const FILEFORMATINFO *pFileFormatInfo);

    void setFileFormatExt(const QString &sFileFormatExt);

    void setFileFormatSize(qint64 nFileFormatSize);

    // Filesystem helpers
    static bool setFileDateTime(const QString &sFileName, const QDateTime &dateTime);
    static QDateTime winFileTimeToQDateTime(quint64 nWinFileTime);
    static bool setFileProperties(const QMap<FPART_PROP, QVariant> &mapProperties, const QString &sFileName);

    virtual OFFSETSIZE getSignOffsetSize();  // TODO rename

    void setOsType(OSNAME osName);

    void setOsVersion(const QString &sOsVersion);
    virtual QString getOsVersion();
    virtual FILEFORMATINFO getFileFormatInfo(PDSTRUCT *pPdStruct);

    void setEndian(ENDIAN endian);
    void setIsExecutable(bool bIsExecutable);
    void setIsArchive(bool bIsArchive);

    virtual FT getFileType();
    virtual MODE getMode();
    virtual QString getMIMEString();
    virtual qint32 getType();
    virtual QString typeIdToString(qint32 nType);
    virtual ENDIAN getEndian();
    virtual QString getArch();
    virtual QString getFileFormatExt();
    void setFileFormatExtsString(const QString &sFileFormatExts);
    virtual QString getFileFormatExtsString();
    virtual qint64 getFileFormatSize(PDSTRUCT *pPdStruct);
    virtual bool isSigned();
    virtual OSNAME getOsName();

    bool isPacked(double dEntropy);
    virtual bool isExecutable();
    virtual bool isArchive();

    static quint8 random8();
    static quint16 random16();
    static quint32 random32();
    static quint64 random64();
    static quint64 random(quint64 nLimit);
    static QString randomString(qint32 nSize);

    static QString fileTypeIdToString(FT fileType);
    static QString xfTypeIdToString(XFTYPE xfType);
    static QString xfTypeIdToFtString(XFTYPE xfType);
    // static QString fileTypeIdToExts(FT fileType);  // TODO move to classes
    static FT ftStringToFileTypeId(QString sFileType);
    static QString fileTypeIdToFtString(FT fileType);
    static QString fileTypesToString(const QSet<FT> &stResult);
    static QSet<FT> stringToFileTypes(const QString &sString);

    static QString convertFileName(const QString &sFileName);
    // static QString convertPathName(const QString &sPathName);

    OS_STRING getOsAnsiString(qint64 nOffset, qint64 nSize);

    struct FFOPTIONS {
        QList<QString> *pListFileNames;
        bool bSubdirectories;
        bool *pbIsStop;
        qint32 *pnNumberOfFiles;
        // TODO filter
    };

    static void findFiles(const QString &sDirectoryName, FFOPTIONS *pFFOption, qint32 nLevel = 0);
    static void findFiles(const QString &sDirectoryName, QList<QString> *pListFileNames, PDSTRUCT *pPdStruct = nullptr);
    static void findFiles(const QString &sDirectoryName, QList<QString> *pListFileNames, bool bSubDirectories, qint32 nLevel, PDSTRUCT *pPdStruct = nullptr);

    static qint32 getNumberOfFiles(const QString &sDirectoryName, bool bSubDirectories, qint32 nLevel, PDSTRUCT *pPdStruct = nullptr);

    static QString regExp(const QString &sRegExp, const QString &sString, qint32 nIndex);
    static bool isRegExpPresent(const QString &sRegExp, const QString &sString);
    static qint32 getRegExpCount(const QString &sRegExp, const QString &sString);  // TODO Check!
    static QString getRegExpSection(const QString &sRegExp, const QString &sString, qint32 nStart, qint32 nEnd);
    static bool isRegExpValid(const QString &sRegExp);
    qint64 read_array_process(qint64 nOffset, char *pBuffer, qint64 nMaxSize, PDSTRUCT *pPdStruct = nullptr);
    qint64 read_array(qint64 nOffset, char *pBuffer, qint64 nMaxSize);
    QByteArray read_array(qint64 nOffset, qint64 nSize);
    QByteArray read_array_process(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    qint64 write_array_process(qint64 nOffset, const char *pBuffer, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    qint64 write_array_process(qint64 nOffset, const QByteArray &baData, PDSTRUCT *pPdStruct = nullptr);
    qint64 write_array(qint64 nOffset, const char *pBuffer, qint64 nSize);
    qint64 write_array(qint64 nOffset, const QByteArray &baData);

    static QByteArray read_array_process(QIODevice *pDevice, qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    static qint64 read_array_process(QIODevice *pDevice, qint64 nOffset, char *pBuffer, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    static qint64 write_array_process(QIODevice *pDevice, qint64 nOffset, char *pBuffer, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    static qint64 write_array_process(QIODevice *pDevice, qint64 nOffset, const QByteArray &baData, PDSTRUCT *pPdStruct = nullptr);
    static QByteArray read_array(QIODevice *pDevice, qint64 nOffset, qint64 nSize);
    static qint64 write_array(QIODevice *pDevice, qint64 nOffset, const char *pBuffer, qint64 nSize);
    static qint64 write_array(QIODevice *pDevice, qint64 nOffset, const QByteArray &baData);

    quint8 read_uint8(qint64 nOffset);
    qint8 read_int8(qint64 nOffset);
    quint16 read_uint16(qint64 nOffset, bool bIsBigEndian = false);
    qint16 read_int16(qint64 nOffset, bool bIsBigEndian = false);
    quint32 read_uint32(qint64 nOffset, bool bIsBigEndian = false);
    qint32 read_int32(qint64 nOffset, bool bIsBigEndian = false);
    quint64 read_uint64(qint64 nOffset, bool bIsBigEndian = false);
    qint64 read_int64(qint64 nOffset, bool bIsBigEndian = false);
    float read_float16(qint64 nOffset, bool bIsBigEndian = false);  // TODO Check
    float read_float(qint64 nOffset, bool bIsBigEndian = false);    // TODO Check
    double read_double(qint64 nOffset, bool bIsBigEndian = false);  // TODO Check

    quint32 read_uint24(qint64 nOffset,
                        bool bIsBigEndian = false);  // Uses UPX in header
    qint32 read_int24(qint64 nOffset, bool bIsBigEndian = false);

    qint64 write_ansiString(qint64 nOffset, const QString &sString, qint64 nMaxSize = -1);
    void write_ansiStringFix(qint64 nOffset, qint64 nSize, const QString &sString);

    qint64 write_unicodeString(qint64 nOffset, const QString &sString, qint64 nMaxSize = -1, bool bIsBigEndian = false);

    QString read_ansiString(qint64 nOffset, qint64 nMaxSize = 256);
    QString read_unicodeString(qint64 nOffset, qint64 nMaxSize = 256, bool bIsBigEndian = false);
    QString read_utf32String(qint64 nOffset, qint64 nMaxByteSize = 256, bool bIsBigEndian = false);
    QString read_ucsdString(qint64 nOffset);
    QString read_utf8String(qint64 nOffset, qint64 nMaxSize = 256);
    QString _read_utf8String(qint64 nOffset, qint64 nMaxSize = 256);
    static QString _read_utf8String(char *pData, qint64 nMaxSize);
    QString _read_utf8String(qint64 nOffset, char *pData, qint32 nDataSize, qint32 nDataOffset);

    QString read_codePageString(qint64 nOffset, qint64 nMaxByteSize = 256, const QString &sCodePage = "System");
    QString read_msRecordString(const MS_RECORD &record, qint64 nOffset);

    bool isUnicodeStringLatin(qint64 nOffset, qint64 nMaxSize = 256, bool bIsBigEndian = false);

    void write_uint8(qint64 nOffset, quint8 nValue);
    void write_int8(qint64 nOffset, qint8 nValue);
    void write_uint16(qint64 nOffset, quint16 nValue, bool bIsBigEndian = false);
    void write_int16(qint64 nOffset, qint16 nValue, bool bIsBigEndian = false);
    void write_uint32(qint64 nOffset, quint32 nValue, bool bIsBigEndian = false);
    void write_int32(qint64 nOffset, qint32 nValue, bool bIsBigEndian = false);
    void write_uint64(qint64 nOffset, quint64 nValue, bool bIsBigEndian = false);
    void write_int64(qint64 nOffset, qint64 nValue, bool bIsBigEndian = false);
    void write_float16(qint64 nOffset, float fValue,
                       bool bIsBigEndian = false);  // TODO Check
    void write_float(qint64 nOffset, float fValue,
                     bool bIsBigEndian = false);  // TODO Check
    void write_double(qint64 nOffset, double dValue,
                      bool bIsBigEndian = false);  // TODO Check

    QString read_UUID_bytes(qint64 nOffset);                       // uuid [16]
    void write_UUID_bytes(qint64 nOffset, const QString &sValue);  // uuid [16]

    QString read_UUID(qint64 nOffset, bool bIsBigEndian = false);

    static quint8 _read_uint8(const char *pData);
    static qint8 _read_int8(const char *pData);
    static quint16 _read_uint16(const char *pData, bool bIsBigEndian = false);
    static qint16 _read_int16(const char *pData, bool bIsBigEndian = false);
    static quint32 _read_uint24(const char *pData, bool bIsBigEndian = false);
    static quint32 _read_uint32(const char *pData, bool bIsBigEndian = false);
    static qint32 _read_int32(const char *pData, bool bIsBigEndian = false);
    static quint64 _read_uint64(const char *pData, bool bIsBigEndian = false);
    static qint64 _read_int64(const char *pData, bool bIsBigEndian = false);
    static QString _read_ansiString(const char *pData, qint32 nMaxSize = 50);
    static QByteArray _read_byteArray(const char *pData, qint32 nSize);
    static float _read_float(const char *pData,
                             bool bIsBigEndian = false);  // TODO Check
    static double _read_double(const char *pData,
                               bool bIsBigEndian = false);  // TODO Check

    static quint64 _read_value(MODE mode, const char *pData, bool bIsBigEndian = false);
    // TODO read uin64, freg

    static quint8 _read_uint8_safe(char *pBuffer, qint32 nBufferSize, qint32 nOffset);
    static quint16 _read_uint16_safe(char *pBuffer, qint32 nBufferSize, qint32 nOffset, bool bIsBigEndian = false);
    static quint32 _read_uint32_safe(char *pBuffer, qint32 nBufferSize, qint32 nOffset, bool bIsBigEndian = false);
    static quint64 _read_uint64_safe(char *pBuffer, qint32 nBufferSize, qint32 nOffset, bool bIsBigEndian = false);
    static QString _read_ansiString_safe(char *pBuffer, qint32 nBufferSize, qint32 nOffset, qint32 nMaxSize = 512);

    static bool _read_bool_safe(char *pBuffer, qint32 nBufferSize, qint32 nBitPosition);
    static bool _read_bool_safe_rev(char *pBuffer, qint32 nBufferSize, qint32 nBitPosition);
    static quint32 _getBitCount_safe(char *pBuffer, qint32 nBufferSize);

    static void _write_uint8(char *pData, quint8 nValue);
    static void _write_int8(char *pData, qint8 nValue);
    static void _write_uint16(char *pData, quint16 nValue, bool bIsBigEndian = false);
    static void _write_int16(char *pData, qint16 nValue, bool bIsBigEndian = false);
    static void _write_uint32(char *pData, quint32 nValue, bool bIsBigEndian = false);
    static void _write_int32(char *pData, qint32 nValue, bool bIsBigEndian = false);
    static void _write_uint64(char *pData, quint64 nValue, bool bIsBigEndian = false);
    static void _write_int64(char *pData, qint64 nValue, bool bIsBigEndian = false);
    static void _write_float(char *pData, float fValue,
                             bool bIsBigEndian = false);  // TODO Check
    static void _write_double(char *pData, double dValue,
                              bool bIsBigEndian = false);  // TODO Check

    static void _write_value(MODE mode, char *pData, quint64 nValue, bool bIsBigEndian = false);
    // TODO write uin64, freg

    quint8 read_bcd_uint8(qint64 nOffset);
    quint16 read_bcd_uint16(qint64 nOffset, bool bIsBigEndian = false);
    quint16 read_bcd_uint32(qint64 nOffset, bool bIsBigEndian = false);
    quint16 read_bcd_uint64(qint64 nOffset, bool bIsBigEndian = false);

    quint8 _bcd_decimal(quint8 nValue);

    qint64 _find_array(ST st, qint64 nOffset, qint64 nSize, const char *pArray, qint64 nArraySize, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_array(qint64 nOffset, qint64 nSize, const char *pArray, qint64 nArraySize, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_byteArray(qint64 nOffset, qint64 nSize, const QByteArray &baData, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_uint8(qint64 nOffset, qint64 nSize, quint8 nValue, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_int8(qint64 nOffset, qint64 nSize, qint8 nValue, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_uint16(qint64 nOffset, qint64 nSize, quint16 nValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_int16(qint64 nOffset, qint64 nSize, qint16 nValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_uint32(qint64 nOffset, qint64 nSize, quint32 nValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_int32(qint64 nOffset, qint64 nSize, qint32 nValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_uint64(qint64 nOffset, qint64 nSize, quint64 nValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_int64(qint64 nOffset, qint64 nSize, qint64 nValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_float(qint64 nOffset, qint64 nSize, float fValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_double(qint64 nOffset, qint64 nSize, double dValue, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);

    static void endian_float(float *pValue, bool bIsBigEndian);
    static void endian_double(double *pValue, bool bIsBigEndian);

    qint64 find_ansiString(qint64 nOffset, qint64 nSize, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_unicodeString(qint64 nOffset, qint64 nSize, const QString &sString, bool bIsBigEndian, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_utf8String(qint64 nOffset, qint64 nSize, const QString &sString, PDSTRUCT *pPdStruct = nullptr);

    // Signature Format:
    // - Hex bytes: AA-FF or aa-ff (case insensitive, spaces ignored)
    // - Wildcards: .. or ?? (matches any byte, converted to .. internally)
    // - ASCII strings: 'string' (converted to hex automatically)
    // - Relative offset: $ ($$=1 byte, $$$$=2 bytes, $$$$$$$$=4 bytes, $$$$$$$$$$$$$$$$=8 bytes)
    // - Absolute address: # (####=4 bytes, ########=8 bytes, ##=2 bytes, ##=1 byte)
    // - Find pattern: + (e.g., ++4D5A searches for 4D5A within 64-byte window, each + adds 32 bytes)
    // - ANSI character: %% (matches printable ASCII 0x20-0x7E, each pair=1 byte)
    // - Not ANSI: !% (matches non-printable ASCII, each pair=1 byte)
    // - Not ANSI and not null: _% (matches non-ASCII and non-zero, each pair=1 byte)
    // - ANSI alphanumeric: %& (matches 0-9, A-Z, a-z, each pair=1 byte)
    // - Not null: ** (matches any non-zero byte, each pair=1 byte)
    // Examples: "4D5A..0003", "'PE'0000", "E9$$$$$$$$", "68########", "23%%%%%%%%%%2F"

    enum SIGBYTETYPE {
        SIGBYTETYPE_HEX,
        SIGBYTETYPE_WILDCARD,
        SIGBYTETYPE_ANSI,
        SIGBYTETYPE_NOT_ANSI,
        SIGBYTETYPE_NOT_ANSI_AND_NOT_NULL,
        SIGBYTETYPE_ANSI_ALPHANUMERIC,
        SIGBYTE_NOT_NULL
    };

    // SigByte format: {type:SIGBYTETYPE quint8, value:QByteArray (for hex) quint8}

    QByteArray _signatureToSigBytes(const QString &sSignature, PDSTRUCT *pPdStruct = nullptr);
    bool _compareSigBytes(const QByteArray &baSigBytes, const QByteArray &baData, PDSTRUCT *pPdStruct = nullptr);
    bool _compareSigBytes(const char *pSigBytes, qint64 nSigBytesSize, const char *pData, qint64 nDataSize, PDSTRUCT *pPdStruct = nullptr);
    bool _compareSigBytesWithLifetime(const char *pSigBytes, qint64 nSigBytesSize, const char *pData, qint64 nDataSize, PDSTRUCT *pPdStruct,
                                      const PDSTRUCTLIFETIME &progressLifetime);
    qint64 _findSigBytes(qint64 nOffset, qint64 nSize, const char *pSigBytes, qint64 nSigBytesSize, PDSTRUCT *pPdStruct = nullptr);

    QList<qint64> find_signatures(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, const QStringList &signatures, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_signature(qint64 nOffset, qint64 nSize, const QString &sSignature, qint64 *pnResultSize = 0, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_signature(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, const QString &sSignature, qint64 *pnResultSize = nullptr,
                          PDSTRUCT *pPdStruct = nullptr);
    qint64 find_ansiStringI(qint64 nOffset, qint64 nSize, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_unicodeStringI(qint64 nOffset, qint64 nSize, const QString &sString, bool bIsBigEndian, PDSTRUCT *pPdStruct = nullptr);
    qint64 find_utf8StringI(qint64 nOffset, qint64 nSize, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    // TODO find_codePageString
    // TODO find_codePageStringI

    static quint8 getBits_uint8(quint8 nValue, qint32 nBitOffset, qint32 nBitSize);
    static quint16 getBits_uint16(quint16 nValue, qint32 nBitOffset, qint32 nBitSize);
    static quint32 getBits_uint32(quint32 nValue, qint32 nBitOffset, qint32 nBitSize);
    static quint64 getBits_uint64(quint64 nValue, qint32 nBitOffset, qint32 nBitSize);

    struct STRINGSEARCH_OPTIONS {
        // TODO more
        qint32 nLimit;
        qint64 nMinLenght;
        qint64 nMaxLenght;
        bool bAnsi;
        // bool bUTF8;
        bool bUnicode;
        bool bNullTerminated;
        bool bFullUnicode = false;  // Opt in to scripts outside the traditional Latin/Cyrillic search.
        QString sMask;
        // QString sANSICodec;
        bool bLinks;
    };

    struct SIGNATUREDB_RECORD {
        qint32 nNumber;
        QString sName;
        ENDIAN endian;
        QString sSignature;
        QString sPatch;
    };

    enum SF {
        SF_BEGIN = 0,
        SF_CURRENTOFFSET
    };

    enum SEARCHMODE {
        SEARCHMODE_STRING = 0,
        SEARCHMODE_SIGNATURE,
        SEARCHMODE_VALUE
    };

    struct SEARCHDATA {
        qint64 nResultOffset;
        qint64 nResultSize;
        qint64 nCurrentOffset;
        SF startFrom;
        QVariant varValue;
        VT valueType;
        ENDIAN endian;
        bool bIsInit;
    };

    bool _addMultiSearchStringRecord(QVector<MS_RECORD> *pList, MS_RECORD *pRecord, QString sString, STRINGSEARCH_OPTIONS *pSsOptions);
    bool _addMultiSearchStringRecordOptimized(QVector<MS_RECORD> *pList, MS_RECORD *pRecord, const QString &sString, STRINGSEARCH_OPTIONS *pSsOptions,
                                              QRegularExpression *pRegex);

    QVector<MS_RECORD> multiSearch_allStrings(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, STRINGSEARCH_OPTIONS ssOptions, PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_allStrings2(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, STRINGSEARCH_OPTIONS ssOptions, PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_ansiStrings(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, STRINGSEARCH_OPTIONS ssOptions, PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_unicodeStrings(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, STRINGSEARCH_OPTIONS ssOptions, PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_signature(qint64 nOffset, qint64 nSize, qint32 nLimit, const QString &sSignature, quint32 nInfo, PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_signature(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, qint32 nLimit, const QString &sSignature, quint32 nInfo,
                                             PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_value(qint64 nOffset, qint64 nSize, qint32 nLimit, QVariant varValue, VT valueType, bool bIsBigEndian, PDSTRUCT *pPdStruct = nullptr);
    QVector<MS_RECORD> multiSearch_value(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, qint32 nLimit, QVariant varValue, VT valueType, bool bIsBigEndian,
                                         PDSTRUCT *pPdStruct = nullptr);

    qint64 find_value(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, QVariant varValue, VT valueType, bool bIsBigEndian, qint64 *pnResultSize,
                      PDSTRUCT *pPdStruct = nullptr);

    QVariant read_value(VT valueType, qint64 nOffset, qint64 nSize, bool bIsBigEndian = false, PDSTRUCT *pPdStruct = nullptr);

    static QString valueTypeToString(VT valueType, qint32 nSize);
    static QString getValueString(QVariant varValue, VT valueType, bool bTypesAsHex = false);
    static qint32 getValueSize(QVariant varValue, VT valueType);
    static VT getValueType(quint64 nValue);
    static qint32 getBaseValueSize(VT valueType);

    static qint32 getValueSymbolSize(VT valueType);
    static bool isIntegerType(VT valueType);

    static QByteArray getUnicodeString(const QString &sString, bool bIsBigEndian);
    static QByteArray getStringData(VT valueType, const QString &sString, bool bAddNull);

    bool isSignaturePresent(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, const QString &sSignature, PDSTRUCT *pPdStruct = nullptr);
    static bool isSignatureValid(const QString &sSignature, PDSTRUCT *pPdStruct = nullptr);

    static bool createFile(const QString &sFileName, qint64 nFileSize = 0);
    // Wraps an ABSOLUTE path in the Win32 extended-length form so the raw
    // Win32 calls in this project are not capped at MAX_PATH. Qt's own file
    // classes already handle long paths; only our direct GetFileAttributesW /
    // SetFileAttributesW calls were failing, and they fail CLOSED - a valid
    // just-published file past the cap was reported as an unsafe reparse
    // point, which aborted extraction and left a rollback journal behind.
    // Returns the input unchanged on non-Windows platforms.
    static QString winExtendedNativePath(const QString &sAbsolutePath);
    static bool isFileExists(const QString &sFileName, bool bTryToOpen = false);
    static bool removeFile(const QString &sFileName);
    static bool copyFile(const QString &sSrcFileName, const QString &sDestFileName);
    static bool moveFile(const QString &sSrcFileName, const QString &sDestFileName);
    static bool moveFileToDirectory(const QString &sSrcFileName, const QString &sDestDirectory);
    static QString convertFileNameSymbols(const QString &sFileName, const QString &sDefaultString = "_");
    static QString fixFileName(const QString &sFileName);
    static QString getBaseFileName(const QString &sFileName);
    static bool createDirectory(const QString &sDirectoryName);
    static bool isDirectoryExists(const QString &sDirectoryName);
    static bool removeDirectory(const QString &sDirectoryName);
    static bool isDirectoryEmpty(const QString &sDirectoryName);
    static QDateTime getDirectoryLatestModificationDate(const QString &sDirectoryName);

    static bool createEmptyFile(const QString &sFileName);

    static QByteArray readFile(const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);
    static bool readFile(const QString &sFileName, char *pBuffer, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);

    static void _copyMemory(char *pDest, const char *pSource, qint64 nSize);
    static void _zeroMemory(char *pDest, qint64 nSize);
    static bool _isMemoryZeroFilled(char *pSource, qint64 nSize);
    static bool _isMemoryNotNull(char *pSource, qint64 nSize);
    static bool _isMemoryAnsi(char *pSource, qint64 nSize);
    static bool _isMemoryNotAnsi(char *pSource, qint64 nSize);
    static bool _isMemoryNotAnsiAndNull(char *pSource, qint64 nSize);
    static bool _isMemoryAnsiNumber(char *pSource, qint64 nSize);
    static bool devicesAlias(QIODevice *pFirstDevice, QIODevice *pSecondDevice);
    static bool copyDeviceMemory(QIODevice *pSourceDevice, qint64 nSourceOffset, QIODevice *pDestDevice, qint64 nDestOffset, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    bool copyMemory(qint64 nSourceOffset, qint64 nDestOffset, qint64 nSize, quint32 nBufferSize = 1, bool bReverse = false);
    bool zeroFill(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    static bool compareMemory(const char *pMemory1, const char *pMemory2, qint64 nSize);
    // For strings compare
    static bool compareMemoryByteI(quint8 *pMemory, const quint8 *pMemoryU, const quint8 *pMemoryL,
                                   qint64 nSize);  // Ansi
    static bool compareMemoryWordI(quint16 *pMemory, const quint16 *pMemoryU, const quint16 *pMemoryL,
                                   qint64 nSize);  // Unicode

    bool isOffsetValid(qint64 nOffset, qint64 nTotalSize);
    bool isOffsetValid(qint64 nOffset);
    bool isAddressValid(XADDR nAddress);
    bool isRelAddressValid(qint64 nRelAddress);
    bool isAddressPhysical(XADDR nAddress);

    XADDR offsetToAddress(qint64 nOffset);
    qint64 addressToOffset(XADDR nAddress);
    XADDR offsetToRelAddress(qint64 nOffset);
    qint64 relAddressToOffset(qint64 nRelAddress);

    static bool isEOD(_MEMORY_MAP *pMemoryMap, qint64 nOffset);
    static bool isOffsetValid(_MEMORY_MAP *pMemoryMap, qint64 nOffset);
    static bool isOffsetAndSizeValid(_MEMORY_MAP *pMemoryMap, OFFSETSIZE *pOsRegion);
    bool isOffsetAndSizeValid(qint64 nOffset, qint64 nSize);
    static bool isOffsetAndSizeValid(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize);
    static bool isOffsetAndSizeValid(QIODevice *pDevice, qint64 nOffset, qint64 nSize);

    static bool isAddressValid(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static bool isRelAddressValid(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);

    static bool isAddressPhysical(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static bool isRelAddressPhysical(_MEMORY_MAP *pMemoryMap, XADDR nAddress);

    static XADDR offsetToAddress(_MEMORY_MAP *pMemoryMap, qint64 nOffset);
    static qint64 addressToOffset(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static XADDR offsetToRelAddress(_MEMORY_MAP *pMemoryMap, qint64 nOffset);
    static qint64 relAddressToOffset(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);
    static XADDR relAddressToAddress(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);
    static qint64 addressToRelAddress(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static XADDR segmentRelOffsetToAddress(_MEMORY_MAP *pMemoryMap, quint16 nSegment, XADDR nRelOffset);
    static qint64 locationToOffset(_MEMORY_MAP *pMemoryMap, LT locType, XADDR nLocation);
    static qint64 locToOffset(_MEMORY_MAP *pMemoryMap, const XLOC &xLoc);
    static XLOC offsetToLoc(qint64 nOffset);

    static XADDR getSegmentAddress(quint16 nSegment, quint16 nAddress);

    static _MEMORY_RECORD getMemoryRecordByOffset(_MEMORY_MAP *pMemoryMap, qint64 nOffset);
    static _MEMORY_RECORD getMemoryRecordByAddress(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static _MEMORY_RECORD getMemoryRecordByRelAddress(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);
    static _MEMORY_RECORD getMemoryRecordByIndex(_MEMORY_MAP *pMemoryMap, qint32 nIndex);

    static qint32 getMemoryIndexByOffset(_MEMORY_MAP *pMemoryMap, qint64 nOffset);

    static qint32 addressToFileTypeNumber(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static qint32 relAddressToFileTypeNumber(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);
    static bool isAddressInHeader(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static bool isRelAddressInHeader(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);

    static QString getLoadSectionNameByOffset(_MEMORY_MAP *pMemoryMap, qint64 nOffset);

    static bool isSolidAddressRange(_MEMORY_MAP *pMemoryMap, XADDR nAddress, qint64 nSize);
    static bool isPhysicalAddressRange(_MEMORY_MAP *pMemoryMap, XADDR nAddress, qint64 nSize);

    QString getMemoryRecordInfoByOffset(qint64 nOffset);
    QString getMemoryRecordInfoByAddress(XADDR nAddress);
    QString getMemoryRecordInfoByRelAddress(qint64 nRelAddress);
    static QString getMemoryRecordInfoByOffset(_MEMORY_MAP *pMemoryMap, qint64 nOffset);
    static QString getMemoryRecordInfoByAddress(_MEMORY_MAP *pMemoryMap, XADDR nAddress);
    static QString getMemoryRecordInfoByRelAddress(_MEMORY_MAP *pMemoryMap, qint64 nRelAddress);
    static QString getMemoryRecordName(_MEMORY_RECORD *pMemoryRecord);

    enum MAPMODE {
        MAPMODE_UNKNOWN = 0,
        MAPMODE_REGIONS,
        MAPMODE_SEGMENTS,
        MAPMODE_SECTIONS,
        MAPMODE_OBJECTS,
        MAPMODE_STREAMS,
        MAPMODE_MAPS,
        MAPMODE_DATA
    };

    static QString mapModeToString(MAPMODE mapMode);

    virtual QList<MAPMODE> getMapModesList();

    virtual bool _initMemoryMap(_MEMORY_MAP *pMemoryMap, PDSTRUCT *pPdStruct);
    virtual void _processMemoryMap(_MEMORY_MAP *pMemoryMap, QList<FPART> *pListFParts, PDSTRUCT *pPdStruct);

    virtual _MEMORY_MAP getMemoryMap(MAPMODE mapMode = MAPMODE_UNKNOWN, PDSTRUCT *pPdStruct = nullptr);
    _MEMORY_MAP _getMemoryMap(quint32 nFileParts, PDSTRUCT *pPdStruct = nullptr);
    _MEMORY_MAP _getMemoryMap(QList<FPART> *pListFParts, PDSTRUCT *pPdStruct = nullptr);

    _MEMORY_MAP _getSimpleMemoryMap(quint32 nFileParts, PDSTRUCT *pPdStruct = nullptr);
    _MEMORY_MAP getSimpleMemoryMap();

    virtual QList<FPART> getNativeRegions(PDSTRUCT *pPdStruct = nullptr);
    virtual QList<FPART> getNativeSubRegions(PDSTRUCT *pPdStruct = nullptr);
    virtual QList<FPART> getHData(PDSTRUCT *pPdStruct = nullptr);

    static qint32 getNumberOfPhysicalRecords(_MEMORY_MAP *pMemoryMap);
    static qint32 getNumberOfVirtualRecords(_MEMORY_MAP *pMemoryMap);
    static qint32 getNumberOfMemoryMapFileParts(_MEMORY_MAP *pMemoryMap, FILEPART filePart);
    static qint64 getRecordsTotalRowSize(_MEMORY_MAP *pMemoryMap);

    virtual XADDR getBaseAddress();
    virtual void setBaseAddress(XADDR nBaseAddress);
    virtual qint64 getImageSize();

    qint64 _getEntryPointOffset();
    virtual qint64 getEntryPointOffset(_MEMORY_MAP *pMemoryMap);

    virtual void setEntryPointOffset(qint64 nEntryPointOffset);
    XADDR getEntryPointAddress();
    XADDR getEntryPointAddress(_MEMORY_MAP *pMemoryMap);
    virtual XADDR _getEntryPointAddress();

    qint64 getEntryPointRVA();
    qint64 getEntryPointRVA(_MEMORY_MAP *pMemoryMap);

    static XADDR getLowestAddress(_MEMORY_MAP *pMemoryMap);
    static qint64 getTotalVirtualSize(_MEMORY_MAP *pMemoryMap);
    static XADDR positionToVirtualAddress(_MEMORY_MAP *pMemoryMap, qint64 nPosition);

    void setModuleAddress(XADDR nValue);
    XADDR getModuleAddress();

    bool isImage();
    void setIsImage(bool bValue);

    void setMultiSearchCallbackState(bool bState);

    static qint64 getPhysSize(char *pBuffer, qint64 nSize);  // TODO Check!
    static bool isEmptyData(char *pBuffer, qint64 nSize);
    bool compareSignature(const QString &sSignature, qint64 nOffset = 0);
    bool compareSignature(_MEMORY_MAP *pMemoryMap, const QString &sSignature, qint64 nOffset = 0, PDSTRUCT *pPdStruct = nullptr);
    static bool _compareByteArrayWithSignature(const QByteArray &baData, const QString &sSignature);
    static QString _createSignature(const QString &sSignature1, const QString &sSignature2);

    bool compareSignatureOnAddress(const QString &sSignature, XADDR nAddress);
    bool compareSignatureOnAddress(_MEMORY_MAP *pMemoryMap, const QString &sSignature, XADDR nAddress);

    bool compareEntryPoint(const QString &sSignature, qint64 nOffset = 0);
    bool compareEntryPoint(_MEMORY_MAP *pMemoryMap, const QString &sSignature, qint64 nOffset = 0);

    bool moveMemory(qint64 nSourceOffset, qint64 nDestOffset, qint64 nSize);
    static bool moveMemory(QIODevice *pDevice, qint64 nSourceOffset, qint64 nDestOffset, qint64 nSize);

    enum REMOVE_MEMORY_RESULT {
        REMOVE_MEMORY_RESULT_FAILED = 0,
        REMOVE_MEMORY_RESULT_OK,
        REMOVE_MEMORY_RESULT_FAILED_RESTORED,
        REMOVE_MEMORY_RESULT_FAILED_CHANGED
    };

    REMOVE_MEMORY_RESULT removeMemoryEx(qint64 nOffset, qint64 nSize);
    static REMOVE_MEMORY_RESULT removeMemoryEx(QIODevice *pDevice, qint64 nOffset, qint64 nSize);
    bool removeMemory(qint64 nOffset, qint64 nSize);
    static bool removeMemory(QIODevice *pDevice, qint64 nOffset, qint64 nSize);

    static bool dumpToFile(const QString &sFileName, const char *pData, qint64 nDataSize);
    bool dumpToFile(const QString &sFileName, qint64 nDataOffset, qint64 nDataSize, PDSTRUCT *pPdStruct = nullptr);
    static bool dumpToFile(const QString &sFileName, QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);

    bool patchFromFile(const QString &sFileName, qint64 nDataOffset, qint64 nDataSize, PDSTRUCT *pPdStruct = nullptr);

    enum FT_FLAG : quint32 {
        FT_FLAG_EXECUTABLES = 0x00000001U,
        FT_FLAG_ARCHIVES = 0x00000002U,
        FT_FLAG_DOCUMENTS = 0x00000004U,
        FT_FLAG_IMAGES = 0x00000008U,
        FT_FLAG_AUDIO = 0x00000010U,
        FT_FLAG_VIDEO = 0x00000020U,
        FT_FLAG_TEXT = 0x00000040U,
        FT_FLAG_STATICUNPACKERS = 0x00000080U,
        FT_FLAG_SYMBOLS = 0x00000100U,
        FT_FLAG_FORMATS = FT_FLAG_EXECUTABLES | FT_FLAG_ARCHIVES | FT_FLAG_DOCUMENTS | FT_FLAG_IMAGES | FT_FLAG_AUDIO | FT_FLAG_VIDEO | FT_FLAG_TEXT
    };

    // Carrier/target class of a format, for the registry below.
    //
    // FT_FLAG_* answers "which broad category is this in" and one type gets one
    // answer; FTCLASS_* answers "what kind of container is it, and what
    // executable carries it", and one type may legitimately get several.  UPX
    // is the reason: the same reader unpacks COM, MS-DOS EXE, PE32, PE64, ELF
    // and Mach-O stubs (xupx.cpp: _isDOSFormat/_isELFFormat/_isMachFormat and
    // getFileType), so a single "packers" table would hide which carriers are
    // actually covered.
    enum FTCLASS : quint32 {
        FTCLASS_NONE = 0x00000000U,
        FTCLASS_ARCHIVE = 0x00000001U,     // multi-member container
        FTCLASS_STREAM = 0x00000002U,      // one compressed stream, no member table
        FTCLASS_DISKIMAGE = 0x00000004U,   // disk/disc/tape image
        FTCLASS_FILESYSTEM = 0x00000008U,  // mountable file system image
        FTCLASS_PACKAGE = 0x00000010U,     // OS/software package
        FTCLASS_GAME = 0x00000020U,        // game or engine asset container
        FTCLASS_DOCUMENT = 0x00000040U,    // document/compound container
        // Self-extracting archives: the payload is an ordinary archive, the
        // difference is the stub it is glued to.
        FTCLASS_SFX_ANY = 0x00000100U,    // stub architecture not fixed by the identity
        FTCLASS_SFX_MSDOS = 0x00000200U,  // MZ / COM stub
        FTCLASS_SFX_PE32 = 0x00000400U,
        FTCLASS_SFX_PE64 = 0x00000800U,
        FTCLASS_SFX_ELF = 0x00001000U,
        // Installers: a setup program with its own payload format.
        FTCLASS_INSTALLER_MSDOS = 0x00002000U,
        FTCLASS_INSTALLER_PE32 = 0x00004000U,
        FTCLASS_INSTALLER_PE64 = 0x00008000U,
        // Executable packers/protectors: one program in, one program out.
        FTCLASS_PACKER_COM = 0x00010000U,
        FTCLASS_PACKER_MSDOS = 0x00020000U,
        FTCLASS_PACKER_PE32 = 0x00040000U,
        FTCLASS_PACKER_PE64 = 0x00080000U,
        FTCLASS_PACKER_OTHER = 0x00100000U,  // ELF, Mach-O and other carriers
        FTCLASS_EXECUTABLE = 0x00200000U,    // plain executable, opened as a container
        FTCLASS_MASK_SFX = FTCLASS_SFX_ANY | FTCLASS_SFX_MSDOS | FTCLASS_SFX_PE32 | FTCLASS_SFX_PE64 | FTCLASS_SFX_ELF,
        FTCLASS_MASK_INSTALLER = FTCLASS_INSTALLER_MSDOS | FTCLASS_INSTALLER_PE32 | FTCLASS_INSTALLER_PE64,
        FTCLASS_MASK_PACKER = FTCLASS_PACKER_COM | FTCLASS_PACKER_MSDOS | FTCLASS_PACKER_PE32 | FTCLASS_PACKER_PE64 | FTCLASS_PACKER_OTHER,
        FTCLASS_MASK_EXECUTABLECARRIED = FTCLASS_MASK_SFX | FTCLASS_MASK_INSTALLER | FTCLASS_MASK_PACKER
    };

    // One row of the format registry: what the readers in this tree actually
    // decode for a type, and what the format defines that they do not.
    //
    // Every non-empty cell is a claim about code that exists here, not about
    // the published format: pszCodecs lists what a decoder is wired to,
    // pszNotSupported lists what the reader recognises and refuses.  A null
    // cell means "nobody has audited this type yet" and must print as empty -
    // guessing here would make the whole table worthless.
    struct FORMATINFO {
        FT fileType;
        quint32 nClassMask;
        const char *pszVersions;      // format versions/levels/revisions handled
        const char *pszCodecs;        // codecs and ciphers decoded
        const char *pszNotSupported;  // defined by the format, refused by the reader
    };

    static bool isFormatInfoPresent(FT fileType);
    static FORMATINFO getFormatInfo(FT fileType);
    static quint32 getFormatClassMask(FT fileType);
    static QString getFormatVersions(FT fileType);
    static QString getFormatCodecs(FT fileType);
    static QString getFormatNotSupported(FT fileType);
    // Every type the registry has a row for whose class mask intersects
    // nClassMask, in registry order.
    static QList<FT> getFileTypesByClass(quint32 nClassMask);

    QSet<FT> getFileTypes(quint32 nFTFlags);
    static QSet<FT> getFileTypes(QIODevice *pDevice, quint32 nFTFlags);  // mb TODO isImage
    static QSet<FT> getFileTypes(QIODevice *pDevice, qint64 nOffset, qint64 nSize, quint32 nFTFlags);
    static QSet<FT> getFileTypes(const QString &sFileName, quint32 nFTFlags);
    static QSet<FT> getFileTypes(QByteArray *pbaData, quint32 nFTFlags);

    static FT _getPrefFileType(const QSet<XBinary::FT> *pStFileTypes);

    static QList<FT> _getFileTypeListFromSet(const QSet<FT> &stFileTypes, quint32 nFileTypeFlags = FT_FLAG_FORMATS);

    static QString valueToHex(quint8 nValue);
    static QString valueToHex(qint8 nValue);
    static QString valueToHex(quint16 nValue, bool bIsBigEndian = false);
    static QString valueToHex(qint16 nValue, bool bIsBigEndian = false);
    static QString valueToHex(quint32 nValue, bool bIsBigEndian = false);
    static QString valueToHex(qint32 nValue, bool bIsBigEndian = false);
    static QString valueToHex(quint64 nValue, bool bIsBigEndian = false);
    static QString valueToHex(qint64 nValue, bool bIsBigEndian = false);
    static QString valueToHex(float fValue, bool bIsBigEndian = false);
    static QString valueToHex(double dValue, bool bIsBigEndian = false);
    static QString valueToHex(MODE mode, quint64 nValue, bool bIsBigEndian = false);
    static QString valueToHexEx(quint64 nValue, bool bIsBigEndian = false);
    static QString valueToHexOS(quint64 nValue, bool bIsBigEndian = false);
    static QString valueToHexColon(MODE mode, quint64 nValue, bool bIsBigEndian = false);
    static QString xVariantToHex(XVARIANT value);

    static QString thisToString(qint64 nDelta, qint32 nBase = 16);

    static bool checkString_byte(const QString &sValue);
    static bool checkString_word(const QString &sValue);
    static bool checkString_dword(const QString &sValue);
    static bool checkString_qword(const QString &sValue);
    static bool checkString_uint8(const QString &sValue);
    static bool checkString_int8(const QString &sValue);
    static bool checkString_uint16(const QString &sValue);
    static bool checkString_int16(const QString &sValue);
    static bool checkString_uint32(const QString &sValue);
    static bool checkString_int32(const QString &sValue);
    static bool checkString_uint64(const QString &sValue);
    static bool checkString_int64(const QString &sValue);
    static bool checkString_float(const QString &sValue);
    static bool checkString_double(const QString &sValue);

    static QString boolToString(bool bValue);
    static QString getSpaces(qint32 nNumberOfSpaces);

    static QString getUnpackedFileName(QIODevice *pDevice, bool bShort = false);
    static QString getUnpackedFileName(const QString &sFileName);
    static QString getDumpFileName(QIODevice *pDevice);
    static QString getDumpFileName(const QString &sFileName);
    static QString getBackupFileName(QIODevice *pDevice);
    static QString getBackupFileName(const QString &sFileName);
    static QString getResultFileName(QIODevice *pDevice, const QString &sAppendix);
    static QString getResultFileName(const QString &sFileName, const QString &sAppendix);
    static QString getDeviceFileName(QIODevice *pDevice);
    static QString getDeviceFilePath(QIODevice *pDevice);
    static QString getDeviceDirectory(QIODevice *pDevice);
    static QString getDeviceFileBaseName(QIODevice *pDevice);
    static QString getDeviceFileCompleteSuffix(QIODevice *pDevice);
    static QString getDeviceFileSuffix(QIODevice *pDevice);
    static QString getFileDirectory(const QString &sFileName);

    static QIODevice *getBackupDevice(QIODevice *pDevice);
    static bool isBackupPresent(QIODevice *pDevice);
    static bool saveBackup(QIODevice *pDevice);

    static QString getCurrentBackupDate();

    enum FIXUP_WIDTH {
        FIXUP_WIDTH_32 = 4,
        FIXUP_WIDTH_64 = 8
    };

    static QList<qint64> getFixupList(QIODevice *pDevice1, QIODevice *pDevice2, qint64 nDelta, PDSTRUCT *pPdStruct = nullptr);
    static QList<qint64> getFixupList(QIODevice *pDevice1, QIODevice *pDevice2, qint64 nDelta, FIXUP_WIDTH fixupWidth, PDSTRUCT *pPdStruct = nullptr);

    static QString getHash(HASH hash, const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);
    static QString getHash(HASH hash, QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    QString getHash(HASH hash, qint64 nOffset = 0, qint64 nSize = -1, PDSTRUCT *pPdStruct = nullptr);
    QString getHash(HASH hash, QList<OFFSETSIZE> *pListOS, PDSTRUCT *pPdStruct = nullptr);

    static QSet<HASH> getHashMethods();
    static QList<HASH> getHashMethodsAsList();
    static QString hashIdToString(HASH hash);

    static bool isFileHashValid(HASH hash, const QString &sFileName, const QString &sHash);

    static quint32 getAdler32(const QString &sFileName);  // TODO ProcessData
    static quint32 getAdler32(QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    quint32 getAdler32(qint64 nOffset = 0, qint64 nSize = -1, PDSTRUCT *pPdStruct = nullptr);

    // https://reveng.sourceforge.io/crc-catalogue/ TODO
    static void _createCRC32Table(quint32 *pCRCTable, quint32 nPoly = 0xEDB88320);
    static quint32 *_getCRC32Table_EDB88320();
    static quint16 *_getCRC16Table();

    static quint32 _getCRC32(const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);
    static quint32 _getCRC32(QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    static quint32 _getCRC32(QIODevice *pDevice, quint32 nInit, quint32 *pCRCTable, PDSTRUCT *pPdStruct = nullptr);
    static quint32 _getCRC32(const char *pData, qint32 nDataSize, quint32 nInit, quint32 *pCRCTable);
    static quint16 _getCRC16(const char *pData, qint32 nDataSize, quint16 nInit, quint16 *pCRCTable);
    static quint32 _getCRC32(const QByteArray &baData, quint32 nInit, quint32 *pCRCTable);
    static quint16 _getCRC16(const QByteArray &baData, quint16 nInit, quint16 *pCRCTable);
    quint32 _getCRC32(qint64 nOffset = 0, qint64 nSize = -1, quint32 nInit = 0xFFFFFFFF, quint32 *pCRCTable = _getCRC32Table_EDB88320(), PDSTRUCT *pPdStruct = nullptr);
    quint16 _getCRC16(qint64 nOffset = 0, qint64 nSize = -1, quint16 nInit = 0, PDSTRUCT *pPdStruct = nullptr);

    static quint32 _getCRC32ByFileContent(const QString &sFileName);
    static quint32 _getCRC32ByDirectory(const QString &sDirectoryName, bool bRecursive, quint32 nInit = 0xFFFFFFFF);  // TODO PDSTRUCT

    static double getEntropy(const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);
    static double getEntropy(QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    static double getEntropy(QIODevice *pDevice, qint32 nBufferSize, PDSTRUCT *pPdStruct);

    enum BSTATUS {
        BSTATUS_ENTROPY = 0,
        BSTATUS_ZEROS,
        BSTATUS_GRADIENT,
        BSTATUS_TEXT
    };

    double getBinaryStatus(BSTATUS bstatus, qint64 nOffset = 0, qint64 nSize = -1, PDSTRUCT *pPdStruct = nullptr);
    double getBinaryStatus(BSTATUS bstatus, qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct, qint32 nBufferSize);
    bool isZeroFilled(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    static QString scanBufferForEncryptedPe(const char *pData, qint64 nDataSize);
    static QString scanBufferForEncryptedPe(const QByteArray &baData);
    QString scanBufferForEncryptedPe(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);

    BYTE_COUNTS getByteCounts(qint64 nOffset = 0, qint64 nSize = -1, PDSTRUCT *pPdStruct = nullptr);

    void _xor(quint8 nXorValue, qint64 nOffset = 0, qint64 nSize = -1, PDSTRUCT *pPdStruct = nullptr);

    //    static quint32 _ror32(quint32 nValue,quint32 nShift);
    //    static quint32 _rol32(quint32 nValue,quint32 nShift);
    static quint32 getStringCustomCRC32(const QString &sString);

    QIODevice *getDevice();
    quint64 getDeviceGeneration() const;
    // Optional conservative serial for callers that cache read results.
    void setReadFailureTracking(bool enabled) { m_bTrackReadFailures = enabled; }
    quint64 getReadFailureGeneration() const { return m_nReadFailureGeneration; }

    virtual bool isValid(PDSTRUCT *pPdStruct = nullptr);
    static bool isValid(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1, PDSTRUCT *pPdStruct = nullptr);
    static MODE getMode(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1);

    bool isBigEndian();
    bool isLittleEndian();
    bool is8();
    bool is16();
    bool is32();
    bool is64();
    static bool isBigEndian(_MEMORY_MAP *pMemoryMap);
    static bool isLittleEndian(_MEMORY_MAP *pMemoryMap);
    static bool is8(_MEMORY_MAP *pMemoryMap);
    static bool is16(_MEMORY_MAP *pMemoryMap);
    static bool is32(_MEMORY_MAP *pMemoryMap);
    static bool is64(_MEMORY_MAP *pMemoryMap);

    void setVersion(const QString &sVersion);
    void setOptions(const QString &sOptions);
    virtual QString getVersion();
    virtual QString getInfo(PDSTRUCT *pPdStruct = nullptr);

    virtual bool isEncrypted();

    virtual bool isCommentPresent();
    virtual QString getComment();

    virtual bool isExportPresent();
    virtual bool isImportPresent();
    virtual bool isResourcesPresent();
    virtual bool isSymbolsPresent();
    virtual bool isMetadataPresent();

    virtual QVector<XIMPORT_STRUCT> getImportStructs();
    virtual QVector<XEXPORT_STRUCT> getExportStructs();
    virtual QVector<XSYMBOL_STRUCT> getSymbolStructs();
    virtual QVector<XRESOURCE_STRUCT> getResourceStructs();
    virtual QVector<XMETADATA_STRUCT> getMetadataStructs();

    static QString getSignature(QIODevice *pDevice, qint64 nOffset, qint64 nSize);
    QString getSignature(qint64 nOffset, qint64 nSize);

    OFFSETSIZE convertOffsetAndSize(qint64 nOffset,
                                    qint64 nSize);  // TODO rename
    static OFFSETSIZE convertOffsetAndSize(QIODevice *pDevice, qint64 nOffset,
                                           qint64 nSize);  // TODO rename

    static bool compareSignatureStrings(const QString &sBaseSignature, const QString &sOptSignature);  // TODO pdstruct
    static QString stringToHex(const QString &sString);
    static QString hexToString(const QString &sHex);
    static QString floatToString(float fValue, qint32 nPrec = 2);
    static QString doubleToString(double dValue, qint32 nPrec = 2);

    static quint8 hexToUint8(const QString &sHex);
    static qint8 hexToInt8(const QString &sHex);
    static quint16 hexToUint16(const QString &sHex, bool bIsBigEndian = false);
    static qint16 hexToInt16(const QString &sHex, bool bIsBigEndian = false);
    static quint32 hexToUint32(const QString &sHex, bool bIsBigEndian = false);
    static qint32 hexToInt32(const QString &sHex, bool bIsBigEndian = false);
    static quint64 hexToUint64(const QString &sHex, bool bIsBigEndian = false);
    static qint64 hexToInt64(const QString &sHex, bool bIsBigEndian = false);

    static QString invertHexByteString(const QString &sHex);

    static void _swapBytes(char *pSource, qint32 nSize);
    static quint16 swapBytes(quint16 nValue);
    static quint32 swapBytes(quint32 nValue);
    static quint64 swapBytes(quint64 nValue);

    bool isPlainTextType();
    bool isPlainTextType(QByteArray *pbaData);
    bool isUTF8TextType();
    bool isUTF8TextType(QByteArray *pbaData);

    static bool isPlainTextType(QIODevice *pDevice);

    enum UNICODE_TYPE {
        UNICODE_TYPE_NONE = 0,
        UNICODE_TYPE_LE,
        UNICODE_TYPE_BE
    };

    UNICODE_TYPE getUnicodeType();
    UNICODE_TYPE getUnicodeType(QByteArray *pbaData);

    static bool tryToOpen(QIODevice *pDevice);

    bool checkOffsetSize(OFFSETSIZE osRegion);
    bool checkOffsetSize(qint64 nOffset, qint64 nSize);

    static QString get_uint8_full_version(quint8 nValue);
    static QString get_uint16_full_version(quint16 nValue);
    static QString get_uint32_full_version(quint32 nValue);
    static QString get_uint64_full_version(quint64 nValue);
    static QString get_uint16_version(quint16 nValue);
    static QString get_uint32_version(quint32 nValue);
    static bool isResizeEnable(QIODevice *pDevice);
    static bool resize(QIODevice *pDevice, qint64 nSize);

    struct PACKED_UINT {
        bool bIsValid;
        quint64 nValue;
        qint32 nByteSize;
    };

    PACKED_UINT read_uleb128(qint64 nOffset, qint64 nSize);
    static PACKED_UINT _read_uleb128(const char *pData, qint64 nSize);

    PACKED_UINT read_acn1_integer(qint64 nOffset, qint64 nSize);
    static PACKED_UINT _read_acn1_integer(char *pData, qint64 nSize);

    // ASN.1 helpers (moved from XPE)
    QString read_ASN_OIDString(qint64 nOffset, qint64 nSize);
    qint64 read_ASN_Integer(qint64 nOffset, qint64 nSize);
    bool read_ASN_Bool(qint64 nOffset, qint64 nSize);
    QDateTime read_ASN_DateTime(qint64 nOffset, qint64 nSize);
    QString read_ASN_AnsiString(qint64 nOffset, qint64 nSize);

    static PACKED_UINT _read_packedNumber(char *pData, qint64 nSize);
    PACKED_UINT read_packedNumber(qint64 nOffset, qint64 nSize);

    static QList<QString> getListFromFile(const QString &sFileName);

    bool _handleOverlay(_MEMORY_MAP *pMemoryMap);

    qint64 getOverlaySize(PDSTRUCT *pPdStruct = nullptr);
    static qint64 getOverlaySize(_MEMORY_MAP *pMemoryMap, PDSTRUCT *pPdStruct);
    qint64 getOverlayOffset(PDSTRUCT *pPdStruct = nullptr);
    static qint64 getOverlayOffset(_MEMORY_MAP *pMemoryMap, PDSTRUCT *pPdStruct);
    bool isOverlayPresent(PDSTRUCT *pPdStruct = nullptr);
    static bool isOverlayPresent(_MEMORY_MAP *pMemoryMap, PDSTRUCT *pPdStruct);

    bool compareOverlay(const QString &sSignature, qint64 nOffset, PDSTRUCT *pPdStruct);
    bool compareOverlay(_MEMORY_MAP *pMemoryMap, const QString &sSignature, qint64 nOffset, PDSTRUCT *pPdStruct);

    bool addOverlay(char *pData, qint64 nDataSize, PDSTRUCT *pPdStruct);
    bool addOverlay(const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);
    bool removeOverlay();

    bool isSignatureInFilePartPresent(qint32 nFilePartNumber, const QString &sSignature);
    bool isSignatureInFilePartPresent(_MEMORY_MAP *pMemoryMap, qint32 nFilePartNumber, const QString &sSignature, PDSTRUCT *pPdStruct = nullptr);
    // Validate all alternatives, then stop the shared search at its first match.
    bool isAnySignatureInFilePartPresent(_MEMORY_MAP *pMemoryMap, qint32 nFilePartNumber, const QStringList &signatures, PDSTRUCT *pPdStruct = nullptr);

    static QString getStringCollision(const QList<QString> *pListStrings, const QString &sString1, const QString &sString2);

    static bool writeToFile(const QString &sFileName, const QByteArray &baData);
    static bool writeToFile(const QString &sFileName, QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    static bool appendToFile(const QString &sFileName, const QString &sString);  // TODO rename
    static bool clearFile(const QString &sFileName);
    static qint32 getStringNumberFromList(const QList<QString> *pListStrings, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    static qint32 getStringNumberFromListExp(const QList<QString> *pListStrings, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    static bool isStringInListPresent(const QList<QString> *pListStrings, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    static bool isStringInListPresentExp(const QList<QString> *pListStrings, const QString &sString, PDSTRUCT *pPdStruct = nullptr);
    static QString getStringByIndex(const QList<QString> *pListStrings, qint32 nIndex, qint32 nNumberOfStrings = -1);

    static bool isStringUnicode(const QString &sString, qint32 nMaxCheckSize = -1);

    static quint32 elfHash(const quint8 *pData);

    static QString getVersionString(const QString &sString);
    static qint64 getVersionIntValue(const QString &sString);
    static bool checkStringNumber(const QString &sString, quint32 nMin, quint32 nMax);

    enum DT_TYPE {
        DT_TYPE_UNKNOWN = 0,
        DT_TYPE_POSIX,
        DT_TYPE_DOSTIME,
        DT_TYPE_DOSDATE,
        DT_TYPE_UNIXTIME,
        DT_TYPE_FILETIME
    };

    static QDateTime valueToTime(quint64 nValue, DT_TYPE type);
    static QString valueToTimeString(quint64 nValue, DT_TYPE type);
    static QString msecToDate(quint64 nValue);

    // DOS date/time helpers (used by ZIP, RAR, etc.)
    // Validates raw MS-DOS packed date/time values.
    static bool isValidDosDate(quint16 nDosDate);
    static bool isValidDosTime(quint16 nDosTime);
    static bool isValidDosDateTime(quint16 nDosDate, quint16 nDosTime);
    // Converts MS-DOS packed date (nDosDate) and time (nDosTime) into QDateTime (local time).
    // If the values are invalid (e.g., zero month/day), returns an invalid QDateTime.
    static QDateTime dosDateTimeToQDateTime(quint16 nDosDate, quint16 nDosTime);
    // Converts QDateTime to MS-DOS packed date and time format.
    // Returns a pair where first is nDosDate and second is nDosTime.
    // If date/time is invalid or out of DOS range (1980-2107), returns {0, 0}.
    static QPair<quint16, quint16> qDateTimeToDosDateTime(const QDateTime &dateTime);

    static QString valueToFlagsString(quint64 nValue, const QMap<quint64, QString> &mapFlags, VL_TYPE vlType);

    static bool isX86asm(const QString &sArch);  // TODO remove use getDisasmMode
    static QString disasmIdToString(DM disasmMode);
    static QString disasmIdToArch(DM disasmMode);
    static QString syntaxIdToString(SYNTAX syntax);
    static SYNTAX stringToSyntaxId(const QString &sString);
    static QString osNameIdToString(OSNAME osName);
    static ARCH fileFormatInfoToArch(const FILEFORMATINFO *pFileFormatInfo);
    DM getDisasmMode();
    static DM getDisasmMode(_MEMORY_MAP *pMemoryMap);
    static DM getDisasmMode(const QString &sArch, bool bIsBigEndian = false, MODE mode = MODE_UNKNOWN);
    static DM getDisasmMode(FILEFORMATINFO *pFileFormatInfo);
    static DMFAMILY getDisasmFamily(DM disasmMode);
    static DMFAMILY getDisasmFamily(_MEMORY_MAP *pMemoryMap);
    static QList<SYNTAX> getDisasmSyntax(DM disasmMode);
    static MODE getModeFromDisasmMode(DM disasmMode);

    static bool checkFileType(XBinary::FT fileTypeMain, XBinary::FT fileTypeOptional);

    static void filterFileTypes(QSet<XBinary::FT> *pStFileTypes);
    static void filterFileTypes(QSet<XBinary::FT> *pStFileTypes, XBinary::FT fileType);
    static void removeFileTypes(QSet<XBinary::FT> *pStFileTypes);

    static bool isFileTypePresent(QSet<XBinary::FT> *pStFileTypes, QSet<XBinary::FT> *pStAvailableFileTypes);

    struct PERCENTAGE {
        qint64 nCurrentValue;
        qint64 nMaxValue;
        qint32 nCurrentPercentage;
        qint32 nMaxPercentage;
        bool bTimer;
        QElapsedTimer timer;
    };

    static PERCENTAGE percentageInit(qint64 nMaxValue, bool bTimer = false);
    static bool percentageSetCurrentValue(PERCENTAGE *pPercentage, qint64 nCurrentValue);

    static qint64 getTotalOSSize(QList<OFFSETSIZE> *pListOffsetSize);

    static MODE getWidthModeFromSize(quint64 nSize);  // TODO rename check
    static MODE getWidthModeFromSize_32_64(quint64 nSize);
    static MODE getWidthModeFromMemoryMap(_MEMORY_MAP *pMemoryMap);

    static MODE getWidthModeFromByteSize(quint32 nByteSize);
    static quint32 getByteSizeFromWidthMode(MODE mode);

    static bool isAnsiSymbol(quint8 cCode, bool bExtra = false);
    static bool isUTF8Symbol(quint8 cCode, qint32 *pnWidth);
    static bool isUnicodeSymbol(quint16 nCode, bool bExtra = false);
    QString getStringFromIndex(qint64 nOffset, qint64 nSize, qint32 nIndex);

    static QList<QString> getAllFilesFromDirectory(const QString &sDirectory, const QString &sExtension);

    enum OPCODE_STATUS {
        OPCODE_STATUS_SUCCESS = 0,
        OPCODE_STATUS_END
    };

    QList<OPCODE> getOpcodes(qint64 nOffset, XADDR nStartAddress, qint64 nSize, quint32 nType, PDSTRUCT *pPdStruct = nullptr);                            // TODO remove
    virtual XADDR readOpcodes(quint32 nType, char *pData, XADDR nStartAddress, qint64 nSize, QList<OPCODE> *pListOpcodes, OPCODE_STATUS *pOpcodeStatus);  // TODO remove

    bool _read_opcode_uleb128(OPCODE *pOpcode, char **ppData, qint64 *pnSize, XADDR *pnAddress, XADDR *pnResult, const QString &sPrefix);     // TODO remove
    bool _read_opcode_ansiString(OPCODE *pOpcode, char **ppData, qint64 *pnSize, XADDR *pnAddress, XADDR *pnResult, const QString &sPrefix);  // TODO remove

    QList<quint32> get_uint32_list(qint64 nOffset, qint32 nNumberOfRecords, bool bIsBigEndian = false);
    QList<quint64> get_uint64_list(qint64 nOffset, qint32 nNumberOfRecords, bool bIsBigEndian = false);

    static bool _isOffsetsCrossed(qint64 nOffset1, qint64 nSize1, qint64 nOffset2, qint64 nSize2);
    static bool _isAddressCrossed(XADDR nAddress1, qint64 nSize1, XADDR nAddress2, qint64 nSize2);
    static bool _isReplaced(qint64 nOffset, qint64 nSize, QList<MEMORY_REPLACE> *pListMemoryReplace);
    static bool _replaceMemory(qint64 nDataOffset, char *pData, qint64 nDataSize, QList<MEMORY_REPLACE> *pListMemoryReplace);
    static bool _updateReplaces(qint64 nDataOffset, char *pData, qint64 nDataSize, QList<MEMORY_REPLACE> *pListMemoryReplace);

    virtual QList<SYMBOL_RECORD> getSymbolRecords(XBinary::_MEMORY_MAP *pMemoryMap, SYMBOL_TYPE symbolType = SYMBOL_TYPE_ALL);
    static SYMBOL_RECORD findSymbolByAddress(QList<SYMBOL_RECORD> *pListSymbolRecords, XADDR nAddress);     // Check InfoDB
    static SYMBOL_RECORD findSymbolByName(QList<SYMBOL_RECORD> *pListSymbolRecords, const QString &sName);  // Check InfoDB
    static SYMBOL_RECORD findSymbolByOrdinal(QList<SYMBOL_RECORD> *pListSymbolRecords, qint32 nOrdinal);    // Check InfoDB

    static QString generateUUID();

    static QString appendText(const QString &sResult, const QString &sString, const QString &sSeparate);
    static QString appendComma(const QString &sResult, const QString &sString);
    static QString bytesCountToString(quint64 nValue, quint64 nBase = 1024);
    static QString numberToString(quint64 nValue);
    static QString fullVersionByteToString(quint8 nValue);
    static QString fullVersionWordToString(quint16 nValue);
    static QString fullVersionDwordToString(quint32 nValue);
    static QString fullVersionQwordToString(quint64 nValue);
    static QString versionWordToString(quint16 nValue);
    static QString versionDwordToString(quint32 nValue);
    static QString versionDivModByteToString(quint8 nValue);
    static QString versionDivModWordToString(quint16 nValue);
    static QString formatXML(const QString &sXML);

    struct XDWORD {
        quint16 nValue1;
        quint16 nValue2;
    };

    static quint32 make_dword(XDWORD xdword);
    static quint32 make_dword(quint16 nValue1, quint16 nValue2);
    static XDWORD make_xdword(quint32 nValue);

    static QString recordFilePartIdToString(FILEPART id);
    static QString recordFilePartIdToFtString(FILEPART id);

    static bool checkVersionString(const QString &sVersion);
    static QString cleanString(const QString &sString);

    static XVARIANT getXVariant(bool bValue);
    static XVARIANT getXVariant(quint8 nValue);
    static XVARIANT getXVariant(quint16 nValue, bool bIsBigEndian = false);
    static XVARIANT getXVariant(quint32 nValue, bool bIsBigEndian = false);
    static XVARIANT getXVariant(quint64 nValue, bool bIsBigEndian = false);
    static XVARIANT getXVariant(quint64 nValue[2], bool bIsBigEndian = false);
    static XVARIANT getXVariant(quint64 nLow, quint64 nHigh, bool bIsBigEndian = false);
    static XVARIANT getXVariant(quint64 nLow1, quint64 nLow2, quint64 nHigh1, quint64 nHigh2, bool bIsBigEndian = false);
    static XVARIANT getXVariant(quint8 nValue[10], bool bIsBigEndian = false);

    static quint64 xVariantToQword(const XVARIANT &xvariant);

    static quint32 getDwordFromQword(quint64 nValue, qint32 nIndex);
    static quint16 getWordFromQword(quint64 nValue, qint32 nIndex);
    static quint8 getByteFromQword(quint64 nValue, qint32 nIndex);
    static quint16 getWordFromDword(quint32 nValue, qint32 nIndex);
    static quint8 getByteFromDword(quint32 nValue, qint32 nIndex);
    static quint8 getByteFromWord(quint16 nValue, qint32 nIndex);
    static bool getBitFromByte(quint8 nValue, qint32 nIndex);
    static bool getBitFromWord(quint16 nValue, qint32 nIndex);
    static bool getBitFromDword(quint32 nValue, qint32 nIndex);
    static bool getBitFromQword(quint64 nValue, qint32 nIndex);

    static quint64 setDwordToQword(quint64 nInit, quint32 nValue, qint32 nIndex);
    static quint64 setWordToQword(quint64 nInit, quint16 nValue, qint32 nIndex);
    static quint64 setByteToQword(quint64 nInit, quint8 nValue, qint32 nIndex);
    static quint32 setWordToDword(quint32 nInit, quint16 nValue, qint32 nIndex);
    static quint32 setByteToDword(quint32 nInit, quint8 nValue, qint32 nIndex);
    static quint16 setByteToWord(quint16 nInit, quint8 nValue, qint32 nIndex);
    static quint8 setBitToByte(quint8 nInit, bool bValue, qint32 nIndex);
    static quint16 setBitToWord(quint16 nInit, bool bValue, qint32 nIndex);
    static quint32 setBitToDword(quint32 nInit, bool bValue, qint32 nIndex);
    static quint64 setBitToQword(quint64 nInit, bool bValue, qint32 nIndex);

    static bool isXVariantEqual(XVARIANT value1, XVARIANT value2);
    static void clearXVariant(XVARIANT *pVar);

    static MODE getModeOS();

    static PDSTRUCT createPdStruct();
    static PDSTRUCT getPdStructSnapshot(const PDSTRUCT *pPdStruct);
    static void setPdStructInit(PDSTRUCT *pPdStruct, qint32 nIndex, qint64 nTotal);
    static void setPdStructTotal(PDSTRUCT *pPdStruct, qint32 nIndex, qint64 nValue);
    static void setPdStructCurrent(PDSTRUCT *pPdStruct, qint32 nIndex, qint64 nValue);
    static void setPdStructCurrentIncrement(PDSTRUCT *pPdStruct, qint32 nIndex);
    static void setPdStructStatus(PDSTRUCT *pPdStruct, qint32 nIndex, const QString &sStatus);
    static void setPdStructFinished(PDSTRUCT *pPdStruct, qint32 nIndex);
    static void setPdStructInfoString(PDSTRUCT *pPdStruct, const QString &sInfoString);
    static void setPdStructErrorString(PDSTRUCT *pPdStruct, const QString &sErrorString);
    static void clearPdStructInfoString(PDSTRUCT *pPdStruct);
    static void clearPdStructErrorString(PDSTRUCT *pPdStruct);
    static QString getPdStructInfoString(PDSTRUCT *pPdStruct);
    static QString getPdStructErrorString(PDSTRUCT *pPdStruct);
    static qint32 reservePdStructRecord(PDSTRUCT *pPdStruct, qint64 nTotal = 0, const QString &sStatus = QString());
    // Legacy name retained for callers; it now reserves the returned slot.
    static qint32 getFreeIndex(PDSTRUCT *pPdStruct);
    static bool isPdStructFinished(PDSTRUCT *pPdStruct);
    static bool isPdStructNotCanceled(PDSTRUCT *pPdStruct);
    static bool isPdStructSuccess(PDSTRUCT *pPdStruct);
    static bool isPdStructStopped(PDSTRUCT *pPdStruct);
    static void setPdStructStopped(PDSTRUCT *pPdStruct);
    static bool setPdStructDeadline(PDSTRUCT *pPdStruct, qint64 nTimeoutMs);
    static void clearPdStructDeadline(PDSTRUCT *pPdStruct);
    static void disablePdStructDeadline(PDSTRUCT *pPdStruct);
    static bool hasPdStructDeadline(const PDSTRUCT *pPdStruct);
    static bool isPdStructDeadlineDisabled(const PDSTRUCT *pPdStruct);
    static bool isPdStructDeadlineExpired(const PDSTRUCT *pPdStruct);
    static qint32 getPdStructPercentage(PDSTRUCT *pPdStruct);  // 0-100
    static void setPdStructCallback(PDSTRUCT *pPdStruct, PDSTRUCT_CALLBACK pCallback, void *pCallbackUserData, PDSTRUCT_CALLBACK *pPreviousCallback = nullptr,
                                    void **pPreviousCallbackUserData = nullptr);
    static bool compareAndSetPdStructCallback(PDSTRUCT *pPdStruct, PDSTRUCT_CALLBACK pExpectedCallback, void *pExpectedCallbackUserData, PDSTRUCT_CALLBACK pCallback,
                                              void *pCallbackUserData);
    static PDCALLBACKSUBSCRIPTION subscribePdStructCallback(PDSTRUCT *pPdStruct, PDSTRUCT_CALLBACK pCallback, void *pCallbackUserData);
    static bool unsubscribePdStructCallback(PDCALLBACKSUBSCRIPTION *pSubscription);
    static PDSTRUCTLIFETIME retainPdStructLifetime(PDSTRUCT *pPdStruct);
    static bool isPdStructLifetimeAlive(const PDSTRUCTLIFETIME &lifetime);
    static bool setPdStructCurrentChecked(PDSTRUCT *pPdStruct, qint32 nIndex, qint64 nValue, const PDSTRUCTLIFETIME &lifetime);
    static bool setPdStructCurrentIncrementChecked(PDSTRUCT *pPdStruct, qint32 nIndex, const PDSTRUCTLIFETIME &lifetime);
    static bool setPdStructFinishedChecked(PDSTRUCT *pPdStruct, qint32 nIndex, const PDSTRUCTLIFETIME &lifetime);
    static bool invokePdStructCallbackChecked(PDSTRUCT *pPdStruct, const PDSTRUCTLIFETIME &lifetime, qint32 nMinIntervalMs = 100);
    static void invokePdStructCallback(PDSTRUCT *pPdStruct, qint32 nMinIntervalMs = 100);

    struct REGION_FILL {
        quint64 nSize;
        quint8 nByte;
    };

    REGION_FILL getRegionFill(qint64 nOffset, qint64 nSize, qint32 nAlignment);
    static QString getDataString(char *pData, qint32 nDataSize, const QString &sBaseType, bool bIsBigEndian);

    QList<FPART> getHighlights(HLTYPE hlType, PDSTRUCT *pPdStruct = nullptr);
    virtual quint32 hlTypeToFParts(HLTYPE hlType);

    static qint64 align_up(qint64 nValue, qint64 nAlignment);
    static qint64 align_down(qint64 nValue, qint64 nAlignment);

    static char *strCopy(char *dest, const char *src, size_t destSize);
    static QString getAndroidVersionFromApi(quint32 nAPI);
    static QString getiOSVersionFromDarwin(quint32 nDarwin);

    static QString _fromWCharArray(const wchar_t *pWString, qint32 size = -1);
    // Legacy fail-closed shim. Use the capacity overload for all writes.
    static qint32 _toWCharArray(const QString &sString, wchar_t *pWString);
    static qint32 _toWCharArray(const QString &sString, wchar_t *pWString, qint32 nCapacity);

    enum DSMODE {
        DSMODE_NONE = 0,
        DSMODE_NOPRINT_TO_DOT
    };

    static QString dataToString(const QByteArray &baData, DSMODE dsmode);
    static QString convertSignature(const QString &sSignature);

    struct STRINGTABLE_RECORD {
        qint64 nOffsetFromStart;
        QString sString;
        qint32 nSizeInBytes;
    };

    QList<STRINGTABLE_RECORD> getStringTable_ANSI(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct);

    virtual bool isDebugBuild();
    virtual bool isReleaseBuild();

    enum FMT_MSG_TYPE {
        FMT_MSG_TYPE_UNKNOWN = 0,
        FMT_MSG_TYPE_INFO,
        FMT_MSG_TYPE_ERROR,
        FMT_MSG_TYPE_WARNING
    };

    enum FMT_MSG_CODE {
        FMT_MSG_CODE_UNKNOWN = 0,
        FMT_MSG_CODE_INVALID_ENTRYPOINT,
        FMT_MSG_CODE_INVALID_CHECKSUM,
        FMT_MSG_CODE_INVALID_HEADER,
        FMT_MSG_CODE_INVALID_SECTIONALIGNMENT,
        FMT_MSG_CODE_INVALID_FILEALIGNMENT,
        FMT_MSG_CODE_INVALID_RELOCSTABLE,
        FMT_MSG_CODE_INVALID_IMPORTTABLE,
        FMT_MSG_CODE_INVALID_EXPORTTABLE,
        FMT_MSG_CODE_INVALID_RESOURCESTABLE,
        FMT_MSG_CODE_INVALID_SECTIONSTABLE,
    };

    struct FMT_MSG {
        FMT_MSG_TYPE type;
        FMT_MSG_CODE code;
        QVariant value;
        QString sString;
    };

    virtual QList<FMT_MSG> checkFileFormat(bool bDeep, PDSTRUCT *pPdStruct);
    bool isFileFormatValid(bool bDeep, PDSTRUCT *pPdStruct);

    static QList<QString> getFileFormatMessages(const QList<FMT_MSG> *pListFmtMsg);

    static bool isFmtMsgCodePresent(const QList<FMT_MSG> *pListFmtMsgs, FMT_MSG_CODE code, FMT_MSG_TYPE type, PDSTRUCT *pPdStruct);
    static bool _addCheckFormatTest(QList<FMT_MSG> *pListFmtMsgs, bool *pbContinue, FMT_MSG_CODE code, FMT_MSG_TYPE type, const QString &sString, QVariant value,
                                    QString sInfo, bool bFailCase);

    void dumpMemoryMap();
    void dumpHeaders();

    enum CRC_TYPE {
        CRC_TYPE_UNKNOWN = 0,
        CRC_TYPE_EDB88320,
        CRC_TYPE_ADLER32,
        CRC_TYPE_FFFFFFFF_EDB88320_00000000,
        CRC_TYPE_FFFFFFFF_EDB88320_FFFFFFFFF,
        CRC_TYPE_CRC16ARC,                            // ARC-designated reflected polynomial 0xA001, init/xorout 0
        CRC_TYPE_0000_A001_0000 = CRC_TYPE_CRC16ARC,  // Source-compatible alias
        CRC_TYPE_RAR14,                               // RAR 1.4 16-bit additive/rotate checksum
        CRC_TYPE_CRC16                                // Format-designated CRC-16; reflected polynomial 0xA001, init/xorout 0
    };

    static UNPACK_PROP getUnpackCRCProperty(CRC_TYPE crcType);
    static bool isUnpackCRCProperty(UNPACK_PROP unpackProperty);
    static bool isUnpackCRCEnabled(const QMap<UNPACK_PROP, QVariant> &mapProperties);
    static bool isUnpackCRCEnabled(const QMap<UNPACK_PROP, QVariant> &mapProperties, CRC_TYPE crcType);
    static bool getUnpackOutputLimit(const QMap<UNPACK_PROP, QVariant> &mapProperties, qint64 *pnLimit);
    static bool isUnpackOutputSizeAllowed(const QMap<UNPACK_PROP, QVariant> &mapProperties, qint64 nSize);
    static qint64 getReservedUnpackMemory();
    static bool checkCRC(QIODevice *pDevice, CRC_TYPE crcType, QVariant value, PDSTRUCT *pPdStruct = nullptr);

    virtual QList<FPART> getFileParts(quint32 nFileParts, qint32 nLimit = -1, PDSTRUCT *pPdStruct = nullptr);
    static FPART getFPART(FILEPART filePart, const QString &sOriginalName, qint64 nFileOffset, qint64 nFileSize, XADDR nVirtualAddress, qint64 nVirtualSize);

    qint64 getNumberOfArchiveRecords(PDSTRUCT *pPdStruct);
    QList<ARCHIVERECORD> getArchiveRecords(qint32 nLimit, PDSTRUCT *pPdStruct);
    bool packFolderToDevice(QIODevice *pDevice, const QMap<PACK_PROP, QVariant> &mapProperties, const QString &sFolderName, PDSTRUCT *pPdStruct);
    virtual bool unpack(QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);

    virtual QList<QString> getListOfArchiveRecordNames(const QMap<UNPACK_PROP, QVariant> &mapProperties, PDSTRUCT *pPdStruct = nullptr);
    virtual QList<PM_INFO> unpackImplemented();
    virtual QList<PM_INFO> packImplemented();

    // Streaming unpacking API
    virtual bool initUnpack(UNPACK_STATE *pState, const QMap<UNPACK_PROP, QVariant> &mapProperties, PDSTRUCT *pPdStruct = nullptr);
    virtual ARCHIVERECORD infoCurrent(UNPACK_STATE *pState, PDSTRUCT *pPdStruct = nullptr);
    // Device that ARCHIVERECORD::nStreamOffset/nStreamSize address for the
    // session described by pState.  Raw record coordinates only mean something
    // together with the device they were measured on, and every offset-based
    // consumer (XArchive::RECORD, _decompressRecord, ...) reads getDevice().
    // The default therefore declares exactly that contract.  A format that
    // parses a private decoded buffer must either publish index-paired records
    // through markArchiveStreamRecord() or override this, so that the mismatch
    // is detected and reported instead of being silently reinterpreted as
    // member data.
    virtual QIODevice *getRecordStreamDevice(UNPACK_STATE *pState);
    virtual bool unpackCurrent(UNPACK_STATE *pState, QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    virtual bool moveToNext(UNPACK_STATE *pState, PDSTRUCT *pPdStruct = nullptr);
    virtual bool finishUnpack(UNPACK_STATE *pState, PDSTRUCT *pPdStruct = nullptr);
    static bool writeUnpackData(UNPACK_STATE *pState, QIODevice *pDevice, const char *pData, qint64 nSize, PDSTRUCT *pPdStruct = nullptr);
    static bool writeUnpackData(UNPACK_STATE *pState, QIODevice *pDevice, const QByteArray &baData, PDSTRUCT *pPdStruct = nullptr);

    virtual QList<FPART_PROP> getAvailableFPARTProperties();

    // Streaming packing API
    virtual bool initPack(PACK_STATE *pState, QIODevice *pDevice, const QMap<PACK_PROP, QVariant> &mapProperties, PDSTRUCT *pPdStruct = nullptr);
    virtual bool addDevice(PACK_STATE *pState, QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    virtual bool addFile(PACK_STATE *pState, const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);
    virtual bool addFolder(PACK_STATE *pState, const QString &sDirectoryPath, PDSTRUCT *pPdStruct = nullptr);
    virtual bool finishPack(PACK_STATE *pState, PDSTRUCT *pPdStruct = nullptr);

    virtual QVariant calculateHash(QIODevice *pDevice, PDSTRUCT *pPdStruct = nullptr);
    static QVariant calculateHash(const QString &sFileName, PDSTRUCT *pPdStruct = nullptr);

    // pnSkippedEntries (optional): number of members skipped by
    // UNPACK_PROP_CONTINUEONERROR on a successful best-effort run; 0 otherwise.
    bool unpackToFolder(const QString &sFolderName, const QMap<UNPACK_PROP, QVariant> &mapProperties, PDSTRUCT *pPdStruct = nullptr, qint32 *pnSkippedEntries = nullptr);
    bool unpackSingleStream(QIODevice *pOutDevice, const QMap<UNPACK_PROP, QVariant> &mapProperties, PDSTRUCT *pPdStruct = nullptr);
    // Safely re-open the session, revalidate the expected record identity and
    // publish exactly one member transactionally to a seekable output device.
    bool unpackRecordByIndex(qint32 nRecordIndex, const ARCHIVERECORD *pExpectedRecord, QIODevice *pOutDevice, const QMap<UNPACK_PROP, QVariant> &mapProperties,
                             PDSTRUCT *pPdStruct = nullptr);

protected:
    // Shared, transaction-safe implementation used by archive wrappers that
    // expose logical records from a private decoded transport stream.
    bool _unpackRecordByIndex(qint32 nRecordIndex, const ARCHIVERECORD *pExpectedRecord, QIODevice *pOutDevice, const QMap<UNPACK_PROP, QVariant> &mapProperties,
                              PDSTRUCT *pPdStruct = nullptr);

public:
    struct FFSEARCH_STATE {
        QIODevice *pDevice;     // Input device
        qint64 nStartOffset;    // Start offset for search
        qint64 nSize;           // Size for search
        qint64 nCurrentOffset;  // Current position
        void *pContext;         // Format-specific context (cast to format's context struct)
    };

    struct FFSEARCH_INFO {
        bool bIsValid;
        FT fileTYPE;
        qint64 nOffset;
        qint64 nSize;
        QString sString;
        QString sExt;
    };

    virtual bool initFFSearch(FFSEARCH_STATE *pState, PDSTRUCT *pPdStruct = nullptr);
    virtual FFSEARCH_INFO searchFFNext(FFSEARCH_STATE *pState, PDSTRUCT *pPdStruct = nullptr);
    virtual bool finishFFSearch(FFSEARCH_STATE *pState, PDSTRUCT *pPdStruct = nullptr);

    virtual QList<QString> getSearchSignatures();
    virtual XBinary *createInstance(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1);

    static qint32 getBufferSize(PDSTRUCT *pPdStruct);
    static qint32 getFileBufferSize(PDSTRUCT *pPdStruct);
    static QIODevice *createFileBuffer(qint64 nSize, PDSTRUCT *pPdStruct);
    static QIODevice *createUnpackFileBuffer(qint64 nSize, const QMap<UNPACK_PROP, QVariant> &mapProperties, PDSTRUCT *pPdStruct);
    static void freeFileBuffer(QIODevice **ppBuffer);

    static QString getArchiveRecordComment(const ARCHIVERECORD &record);
    static QString getHandleMethods(const QMap<FPART_PROP, QVariant> &mapProperties);
    // The coordinates an archive-stream record publishes instead of an extent.
    // Such a record describes a member of a PRIVATE decoded stream, so it has
    // no addressable extent on the caller-visible device at all.  Publishing
    // the transport envelope (offset 0, size = the whole container) instead
    // would hand every offset-based consumer a fully valid (offset,size) pair
    // over the raw container, with nothing but a single mutable method field
    // between it and a read: forge the method and the container's own bytes
    // are copied out at the member's declared length.  The record therefore
    // carries coordinates that cannot address anything, which every existing
    // "offset/size must be >= 0" guard already rejects, so the capability is
    // removed rather than merely guarded.
    static const qint64 ARCHIVE_STREAM_NO_EXTENT;
    // True only for the exact no-extent coordinate pair above.
    static bool isArchiveStreamNoExtent(qint64 nStreamOffset, qint64 nStreamSize);
    // Coordinate/identity consistency for a record just produced by a session:
    // an index-paired archive-stream record must carry no extent, and every
    // other record must carry a non-negative one measured on the session's own
    // device.  Every enumerator uses this so the two record shapes cannot be
    // confused for one another.
    static bool isArchiveRecordExtentValid(const ARCHIVERECORD &record);
    // Convert an inner archive record into a safe public record for transport
    // wrappers whose decoded stream is not the caller-visible source device.
    static bool markArchiveStreamRecord(ARCHIVERECORD *pRecord, qint32 nRecordIndex);
    // An opaque per-member digest, derived from the member's position inside
    // the PRIVATE decoded stream plus its own descriptive metadata.  It is a
    // hex string, never a number: no consumer can resolve it against a device,
    // and it does not disclose the private layout it was derived from.  Its
    // only purpose is to keep archive-stream records distinguishable from one
    // another once their coordinates - the field that used to tell two members
    // apart - are gone.
    static QString archiveStreamRecordToken(qint32 nRecordIndex, qint64 nStreamOffset, qint64 nStreamSize, const QMap<FPART_PROP, QVariant> &mapProperties);
    // Does a caller-supplied record describe the same member as one this
    // session just produced?  For an archive-stream record the comparison must
    // not rest on the logical index alone: the index is exactly the field a
    // caller supplies, so two members with identical metadata would otherwise
    // validate against each other's record.  The identity token settles it.
    static bool isSameArchiveRecordIdentity(const ARCHIVERECORD &record, const ARCHIVERECORD &expectedRecord);
    // Returns true only for the exact pseudo-method/index contract.  Numeric
    // strings, floating-point values and out-of-range indices are rejected.
    static bool getArchiveStreamRecordIndex(const QMap<FPART_PROP, QVariant> &mapProperties, qint32 *pnRecordIndex);
    static bool getArchiveStreamRecordIndex(const ARCHIVERECORD &record, qint32 *pnRecordIndex);
    // Decode a coder's raw property bytes into 7-Zip-style parameters, e.g. LZMA2
    // dictionary byte 0x00 -> "12" (2^12 = 4 KiB), LZMA -> "<dictexp>[:lcN:lpN:pbN]".
    // Returns an empty string for methods without decodable parameters.
    static QString getCoderParamsString(HANDLE_METHOD handleMethod, const QByteArray &baProperties);

    struct XFSS_OPTIONS {
        qint32 nLimit;
        qint32 nMinLenght;
        qint32 nMaxLenght;
        bool bANSI;
        bool bUTF8;
        bool bUTF16;
        bool bUTF32;
        quint32 nCodepage;
        ENDIAN endian;
    };

    QVector<MS_RECORD> multiSearch_strings(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, const XFSS_OPTIONS &ssOptions, PDSTRUCT *pPdStruct = nullptr);

    struct INTERNAL_INFO {
        _MEMORY_MAP memoryMap;
    };

    virtual bool handleInternalInfo(PDSTRUCT *pPdStruct);
    virtual void *getInternalInfo(PDSTRUCT *pPdStruct);
    virtual void setInternalInfo(void *pInternalInfo);
    bool isInternalInfoHandled();
    void setIsInternalInfoHandled(bool bState);

    // Internal-info construction is a transaction bound to the exact input
    // device generation.  An active transaction is deliberately not reported
    // as handled: a nested getter fails instead of observing unpublished data.
    quint64 beginInternalInfoTransaction();
    bool isInternalInfoTransactionCurrent(quint64 nTransaction) const;
    bool commitInternalInfoTransaction(quint64 nTransaction, const XBinary::INTERNAL_INFO *pInternalInfo);
    void rollbackInternalInfoTransaction(quint64 nTransaction);

private:
    static QString qcharToHex(QChar cSymbol);

    QList<qint64> _findSignatures(_MEMORY_MAP *pMemoryMap, qint64 nOffset, qint64 nSize, const QStringList &signatures, bool bStopOnFirst, PDSTRUCT *pPdStruct);

    static QList<SIGNATURE_RECORD> getSignatureRecords(const QString &sSignature, bool *pbValid, PDSTRUCT *pPdStruct);
    bool _compareSignature(_MEMORY_MAP *pMemoryMap, QList<SIGNATURE_RECORD> *pListSignatureRecords, qint64 nOffset, PDSTRUCT *pPdStruct);

    static qint32 _getSignatureSkip(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureNotNull(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureANSI(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureNotANSI(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureNotANSIAndNull(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureANSIAndNumber(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureDelta(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex, bool *pbValid, PDSTRUCT *pPdStruct);
    static qint32 _getSignatureRelOffset(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureAddress(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex);
    static qint32 _getSignatureBytes(QList<SIGNATURE_RECORD> *pListSignatureRecords, const QString &sSignature, qint32 nStartIndex, bool *pbValid, PDSTRUCT *pPdStruct);

protected:
    bool _isOffsetValid(qint64 nOffset);
    void _errorMessage(const QString &sErrorMessage, PDSTRUCT *pPdStruct = nullptr);
    void _infoMessage(const QString &sInfoMessage, PDSTRUCT *pPdStruct = nullptr);
    qint64 _calculateRawSize(PDSTRUCT *pPdStruct);
    static qint64 _calculateRawSize(_MEMORY_MAP *pMemoryMap, PDSTRUCT *pPdStruct);

signals:
    void errorMessage(const QString &sErrorMessage);
    void infoMessage(const QString &sInfoMessage);

private:
    // Input devices are normally owned by the caller.  Track their QObject
    // lifetime so a destroyed external device cannot leave every format parser
    // with a dangling pointer.
    QIODevice *m_pDevice = nullptr;
    quint64 m_nDeviceGeneration;
    quint64 m_nReadFailureGeneration = 0;
    bool m_bTrackReadFailures = false;
    const char *m_pConstMemory;
    QString m_sFileName;
    // Filename construction owns this QFile independently of whichever
    // external device is later selected through setData()/setDevice().
    QFile *m_pFile = nullptr;
    QMutex *m_pReadWriteMutex;
    bool m_bIsImage;
    XADDR m_nBaseAddress;
    qint64 m_nEntryPointOffset;
    XADDR m_nModuleAddress;
    QString m_sArch;
    QString m_sFileFormatExt;
    qint64 m_nFileFormatSize;
    OSNAME m_osName;
    QString m_sOsVersion;
    ENDIAN m_endian;
    MODE m_mode;
    QString m_sVersion;
    QString m_sOptions;
    qint32 m_nType;
    FT m_fileType;
    bool m_bMultiSearchCallback;
    qint64 m_nSize;
    bool m_bIsExecutable;
    bool m_bIsArchive;
    QString m_sFileFormatExts;
    bool m_bIsInternalInfoHandled;
    quint64 m_nInternalInfoEpoch;
    quint64 m_nInternalInfoDeviceGeneration;
    quint64 m_nInternalInfoTransaction;
    // Identity only; never dereferenced.  Unlike QPointer::data(), this keeps
    // the pre-destruction value so source deletion is observable.
    QIODevice *m_pInternalInfoDeviceIdentity;
    XBinary::INTERNAL_INFO m_internalInfo;
};

bool compareMemoryMapRecord(const XBinary::_MEMORY_RECORD &a, const XBinary::_MEMORY_RECORD &b);

#endif  // XBINARY_H
