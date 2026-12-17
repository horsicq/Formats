/* Copyright (c) 2020-2026 hors<horsicq@gmail.com>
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
#ifndef XNE_H
#define XNE_H

#include "xmsdos.h"
#include "xne_def.h"

// https://fd.lod.bz/rbil/interrup/dos_kernel/214b.html#table-01596
class XNE : public XMSDOS {
    Q_OBJECT

public:
    struct INTERNAL_INFO : XMSDOS::INTERNAL_INFO {};

    virtual bool handleInternalInfo(PDSTRUCT *pPdStruct) override;
    virtual void *getInternalInfo(PDSTRUCT *pPdStruct) override;
    virtual void setInternalInfo(void *pInternalInfo) override;

    enum STRUCTID {
        STRUCTID_UNKNOWN = 0,
        STRUCTID_IMAGE_DOS_HEADER,    // Reuse from base via call
        STRUCTID_IMAGE_DOS_HEADEREX,  // Reuse from base via call
        STRUCTID_IMAGE_OS2_HEADER,
        STRUCTID_ENTRY_TABLE,
        STRUCTID_SEGMENT_TABLE,
        STRUCTID_RESOURCE_TABLE,
        STRUCTID_RESIDENT_NAME_TABLE,
        STRUCTID_MODULE_REFERENCE_TABLE,
        STRUCTID_IMPORTED_NAMES_TABLE,
        STRUCTID_NONRESIDENT_NAME_TABLE
    };
    enum TYPE {
        TYPE_UNKNOWN = 0,
        TYPE_EXE,
        TYPE_DLL,
        TYPE_DRIVER,
        TYPE_FONT
        // TODO Check More
    };

    enum NE_BUNDLE_KIND {
        NE_BUNDLE_KIND_UNUSED = 0,
        NE_BUNDLE_KIND_FIXED,
        NE_BUNDLE_KIND_MOVABLE,
        NE_BUNDLE_KIND_CONSTANT
    };

    // Resident / non-resident name table entry (the first entry is the module name / description, ordinal 0)
    struct NE_NAME_RECORD {
        qint64 nOffset;  // file offset of the length byte
        quint8 nLength;
        QString sName;
        quint16 nOrdinal;
    };

    struct NE_MODULE_REFERENCE_RECORD {
        qint64 nOffset;       // file offset of the word in the module reference table
        quint16 nIndex;       // 1-based module index as used by relocations
        quint16 nNameOffset;  // offset into the imported names table
        QString sName;
    };

    struct NE_ENTRY_BUNDLE_RECORD {
        qint64 nOffset;  // file offset of the bundle header
        quint8 nCount;
        quint8 nIndicator;  // 0x00 unused, 0xFE constant, 0xFF movable, else fixed segment number
        NE_BUNDLE_KIND kind;
        quint16 nFirstOrdinal;
    };

    struct NE_ENTRY_RECORD {
        qint64 nOffset;  // file offset of the entry (-1 for entries of unused bundles)
        quint16 nOrdinal;
        NE_BUNDLE_KIND kind;
        quint8 nFlags;
        quint16 nInt3F;   // movable entries only (0x3FCD)
        quint8 nSegment;  // 0 for constant / unused entries
        quint16 nValue;   // offset in segment, or the constant value
    };

    struct NE_RELOCATION_RECORD {
        qint64 nOffset;    // file offset of the 8-byte record
        quint16 nSegment;  // 1-based segment the record belongs to
        XNE_DEF::NE_RELOCATION relocation;
        quint8 nTargetType;  // relocation.nFlags & S_NRRTYP
        bool bIsAdditive;
        QString sModule;    // import targets
        QString sFunction;  // import by name
    };

    struct NE_OS2_RESOURCE_RECORD {
        qint64 nOffset;  // file offset of the 4-byte table entry
        quint16 nTypeID;
        quint16 nNameID;
        quint16 nSegment;  // 1-based segment holding the payload
        quint16 nSegmentFlags;
        qint64 nFileOffset;  // payload
        qint64 nFileSize;
    };

    explicit XNE(QIODevice *pDevice = nullptr, bool bIsImage = false, XADDR nModuleAddress = -1);
    bool isValid(PDSTRUCT *pPdStruct = nullptr) override;
    static bool isValid(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1, PDSTRUCT *pPdStruct = nullptr);
    static MODE getMode(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1);

    qint64 getImageOS2HeaderOffset();
    qint64 getImageOS2HeaderSize();

    XNE_DEF::IMAGE_OS2_HEADER getImageOS2Header();

    quint16 getImageOS2Header_magic();
    quint8 getImageOS2Header_ver();
    quint8 getImageOS2Header_rev();
    quint16 getImageOS2Header_enttab();
    quint16 getImageOS2Header_cbenttab();
    quint32 getImageOS2Header_crc();
    quint16 getImageOS2Header_flags();
    quint16 getImageOS2Header_autodata();
    quint16 getImageOS2Header_heap();
    quint16 getImageOS2Header_stack();
    quint32 getImageOS2Header_csip();
    quint32 getImageOS2Header_sssp();
    quint16 getImageOS2Header_cseg();
    quint16 getImageOS2Header_cmod();
    quint16 getImageOS2Header_cbnrestab();
    quint16 getImageOS2Header_segtab();
    quint16 getImageOS2Header_rsrctab();
    quint16 getImageOS2Header_restab();
    quint16 getImageOS2Header_modtab();
    quint16 getImageOS2Header_imptab();
    quint32 getImageOS2Header_nrestab();
    quint16 getImageOS2Header_cmovent();
    quint16 getImageOS2Header_align();
    quint16 getImageOS2Header_cres();
    quint8 getImageOS2Header_exetyp();
    quint8 getImageOS2Header_flagsothers();
    quint16 getImageOS2Header_pretthunks();
    quint16 getImageOS2Header_psegrefbytes();
    quint16 getImageOS2Header_swaparea();
    quint16 getImageOS2Header_expver();

    void setImageOS2Header_magic(quint16 nValue);
    void setImageOS2Header_ver(quint8 nValue);
    void setImageOS2Header_rev(quint8 nValue);
    void setImageOS2Header_enttab(quint16 nValue);
    void setImageOS2Header_cbenttab(quint16 nValue);
    void setImageOS2Header_crc(quint32 nValue);
    void setImageOS2Header_flags(quint16 nValue);
    void setImageOS2Header_autodata(quint16 nValue);
    void setImageOS2Header_heap(quint16 nValue);
    void setImageOS2Header_stack(quint16 nValue);
    void setImageOS2Header_csip(quint32 nValue);
    void setImageOS2Header_sssp(quint32 nValue);
    void setImageOS2Header_cseg(quint16 nValue);
    void setImageOS2Header_cmod(quint16 nValue);
    void setImageOS2Header_cbnrestab(quint16 nValue);
    void setImageOS2Header_segtab(quint16 nValue);
    void setImageOS2Header_rsrctab(quint16 nValue);
    void setImageOS2Header_restab(quint16 nValue);
    void setImageOS2Header_modtab(quint16 nValue);
    void setImageOS2Header_imptab(quint16 nValue);
    void setImageOS2Header_nrestab(quint32 nValue);
    void setImageOS2Header_cmovent(quint16 nValue);
    void setImageOS2Header_align(quint16 nValue);
    void setImageOS2Header_cres(quint16 nValue);
    void setImageOS2Header_exetyp(quint8 nValue);
    void setImageOS2Header_flagsothers(quint8 nValue);
    void setImageOS2Header_pretthunks(quint16 nValue);
    void setImageOS2Header_psegrefbytes(quint16 nValue);
    void setImageOS2Header_swaparea(quint16 nValue);
    void setImageOS2Header_expver(quint16 nValue);

    qint64 getEntryTableOffset();
    qint64 getEntryTableSize();
    qint64 getSegmentTableOffset();
    qint64 getResourceTableOffset();
    qint64 getResidentNameTableOffset();
    qint64 getModuleReferenceTableOffset();
    qint64 getImportedNamesTableOffset();
    qint64 getNotResindentNameTableOffset();

    virtual bool isImportPresent() override;
    virtual bool isExportPresent() override;
    virtual bool isResourcesPresent() override;

    virtual QVector<XIMPORT_STRUCT> getImportStructs() override;
    virtual QVector<XEXPORT_STRUCT> getExportStructs() override;
    virtual QVector<XRESOURCE_STRUCT> getResourceStructs() override;

    QList<XNE_DEF::NE_SEGMENT> getSegmentList();
    XNE_DEF::NE_SEGMENT _read_NE_SEGMENT(qint64 nOffset);

    bool isImageOS2HeaderComplete();
    quint16 getSegmentShift();  // ne_align, 0 means 9
    qint64 getSegmentFileOffset(const XNE_DEF::NE_SEGMENT &segment);
    qint64 getSegmentFileSize(const XNE_DEF::NE_SEGMENT &segment);

    // N1: cursors over module references, name tables and per-segment relocations
    QList<NE_NAME_RECORD> getResidentNames(PDSTRUCT *pPdStruct = nullptr);
    QList<NE_NAME_RECORD> getNonResidentNames(PDSTRUCT *pPdStruct = nullptr);
    QList<NE_NAME_RECORD> _getNameTable(qint64 nOffset, qint64 nSize, PDSTRUCT *pPdStruct);
    QList<NE_MODULE_REFERENCE_RECORD> getModuleReferences(PDSTRUCT *pPdStruct = nullptr);
    XNE_DEF::NE_RELOCATION _read_NE_RELOCATION(qint64 nOffset);
    QList<NE_RELOCATION_RECORD> getSegmentRelocations(qint32 nSegment, PDSTRUCT *pPdStruct = nullptr);  // nSegment is 1-based
    QList<NE_RELOCATION_RECORD> getRelocations(PDSTRUCT *pPdStruct = nullptr);

    // N3: entry table with explicit bundle kind
    QList<NE_ENTRY_BUNDLE_RECORD> getEntryBundles(PDSTRUCT *pPdStruct = nullptr);
    QList<NE_ENTRY_RECORD> getEntries(PDSTRUCT *pPdStruct = nullptr);
    static QString bundleKindToString(NE_BUNDLE_KIND kind);

    // N4: OS/2 resource table (typeID, nameID) pairs mapped onto the last ne_cres segments
    bool isOS2ResourceTable();
    QList<NE_OS2_RESOURCE_RECORD> getOS2Resources(PDSTRUCT *pPdStruct = nullptr);

    // N5: segment data with NSITER expansion
    QByteArray getSegmentData(qint32 nSegment, bool bExpandIterated = true, bool *pbIsExpanded = nullptr);  // nSegment is 1-based
    static bool expandIteratedData(const QByteArray &baSource, QByteArray *pbaResult, qint64 nMaxSize = 0x10000);

    static QMap<quint64, QString> getImageNEMagics();
    static QMap<quint64, QString> getImageNEMagicsS();
    static QMap<quint64, QString> getImageNEFlagsS();
    static QMap<quint64, QString> getImageNEExetypesS();
    static QMap<quint64, QString> getImageNEFlagsothersS();
    static QMap<quint64, QString> getImageSegmentTypesS();

    static const QString PREFIX_ImageNEMagics;

    qint64 getModuleAddress();

    _MEMORY_MAP getMemoryMap(MAPMODE mapMode = MAPMODE_UNKNOWN, PDSTRUCT *pPdStruct = nullptr) override;
    MODE getMode() override;
    QString getArch() override;
    ENDIAN getEndian() override;
    FT getFileType() override;
    qint32 getType() override;
    qint64 getImageSize() override;
    XADDR _getEntryPointAddress() override;
    OSNAME getOsName() override;
    QString getOsVersion() override;
    QString typeIdToString(qint32 nType) override;

    QString getFileFormatExtsString() override;
    QList<MAPMODE> getMapModesList() override;

    QString structIDToString(quint32 nID) override;
    QString structIDToFtString(quint32 nID) override;
    quint32 ftStringToStructID(const QString &sFtString) override;
    virtual QList<XFHEADER> getXFHeaders(const XFSTRUCT &xfStruct, PDSTRUCT *pPdStruct) override;
    virtual QList<XFRECORD> getXFRecords(FT fileType, quint32 nStructID, const XLOC &xLoc) override;
    // QList<DATA_HEADER> getDataHeaders(const DATA_HEADERS_OPTIONS &dataHeadersOptions, PDSTRUCT *pPdStruct) override;

    QList<XBinary::FPART> getFileParts(quint32 nFileParts, qint32 nLimit = -1, PDSTRUCT *pPdStruct = nullptr) override;
    QList<QString> getSearchSignatures() override;
    XBinary *createInstance(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1) override;

private:
    bool _getSegment(qint32 nSegment, XNE_DEF::NE_SEGMENT *pSegment);  // 1-based, the same entry as getSegmentList()
    // 1-based, the same name as getModuleReferences(); nCount = usable module references, -1 = compute
    QString _getModuleName(quint16 nIndex, qint64 nCount = -1, qint64 nTableOffset = -1, qint64 nNamesOffset = -1);

    INTERNAL_INFO m_internalInfo;
};

#endif  // XNE_H
