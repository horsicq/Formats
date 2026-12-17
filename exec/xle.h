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
#ifndef XLE_H
#define XLE_H

#include "xle_def.h"
#include "xmsdos.h"

class XLE : public XMSDOS {
    Q_OBJECT

public:
    struct INTERNAL_INFO : XMSDOS::INTERNAL_INFO {};

    virtual bool handleInternalInfo(PDSTRUCT *pPdStruct) override;
    virtual void *getInternalInfo(PDSTRUCT *pPdStruct) override;
    virtual void setInternalInfo(void *pInternalInfo) override;

    enum TYPE {
        TYPE_UNKNOWN = 0,
        TYPE_EXE
        // TODO More
    };

    enum LE_PAGE_TYPE {
        LE_PAGE_TYPE_LEGAL = 0,     // physical page in the file
        LE_PAGE_TYPE_ITERATED = 1,  // iterated data (EXEPACK1)
        LE_PAGE_TYPE_INVALID = 2,
        LE_PAGE_TYPE_ZEROFILLED = 3,
        LE_PAGE_TYPE_RANGE = 4,
        LE_PAGE_TYPE_COMPRESSED = 5,  // EXEPACK2 (LX)
        LE_PAGE_TYPE_UNKNOWN = 6
    };

    // L1: physical page layout, one record per object page map entry used by an object
    struct LE_PAGE_RECORD {
        quint32 nObject;      // 1-based object number
        quint32 nObjectPage;  // 0-based page index inside the object
        quint32 nMapIndex;    // 1-based object page map index (logical page number)
        qint64 nMapOffset;    // file offset of the map entry
        XADDR nAddress;       // o32_base + nObjectPage * e32_pagesize
        quint32 nRawOffset;   // LE: 24-bit page number; LX: o32_pagedataoffset
        quint16 nRawSize;     // LX: o32_pagesize; LE: 0
        quint16 nRawFlags;
        LE_PAGE_TYPE pageType;
        bool bIsFileBacked;   // page data is stored in the file and lies inside it
        qint64 nFileOffset;   // -1 if the page has no data in the file
        qint64 nFileSize;     // bytes in the file (LE: page size, last page e32_lastpagesize; LX: o32_pagesize)
        qint64 nLogicalSize;  // bytes of the object covered by this page
    };

    struct LE_MODULE_DIRECTIVE_RECORD {
        qint64 nOffset;  // file offset of the table entry
        XLE_DEF::e32_dir directive;
        bool bIsResident;
    };

    struct LE_FIXUP_PAGE_RECORD {
        qint64 nOffset;         // file offset of the fixup page table entry
        quint32 nPage;          // 1-based page; the last entry (mpages + 1) is the end marker
        quint32 nValue;         // offset into the fixup record table
        qint64 nRecordsOffset;  // file offset of the first record of the page
        qint64 nRecordsSize;    // size of the page's records (0 for the end marker)
    };

    struct LE_FIXUP_RECORD {
        qint64 nOffset;  // file offset of the record
        qint64 nSize;
        quint32 nPage;  // 1-based page
        quint8 nSource;
        quint8 nFlags;
        quint8 nSourceType;               // nSource & S_NRSTYP
        quint8 nTargetType;               // nFlags & S_NRRTYP
        qint16 nSourceOffset;             // first source offset (or the only one)
        QList<qint16> listSourceOffsets;  // all source offsets (S_NRCHAIN list or the single one)
        quint16 nObjectOrModule;          // object number / module ordinal / entry ordinal
        quint32 nTarget;                  // target offset, import ordinal or procedure name offset
        quint32 nAdditive;
    };

    struct LE_VXD_RESOURCE_RECORD {
        qint64 nOffset;  // file offset of the resource header
        quint16 nTypeID;
        QString sType;
        quint16 nNameID;
        QString sName;
        quint16 nFlags;
        qint64 nDataOffset;
        qint64 nDataSize;
    };

    explicit XLE(QIODevice *pDevice = nullptr, bool bIsImage = false, XADDR nModuleAddress = -1);
    virtual bool isValid(PDSTRUCT *pPdStruct = nullptr) override;
    static bool isValid(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1, PDSTRUCT *pPdStruct = nullptr);
    static MODE getMode(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1);

    qint64 getImageVxdHeaderOffset();
    qint64 getImageVxdHeaderSize();
    XLE_DEF::IMAGE_VXD_HEADER getImageVxdHeader();

    quint16 getImageVxdHeader_magic();
    quint8 getImageVxdHeader_border();
    quint8 getImageVxdHeader_worder();
    quint32 getImageVxdHeader_level();
    quint16 getImageVxdHeader_cpu();
    quint16 getImageVxdHeader_os();
    quint32 getImageVxdHeader_ver();
    quint32 getImageVxdHeader_mflags();
    quint32 getImageVxdHeader_mpages();
    quint32 getImageVxdHeader_startobj();
    quint32 getImageVxdHeader_eip();
    quint32 getImageVxdHeader_stackobj();
    quint32 getImageVxdHeader_esp();
    quint32 getImageVxdHeader_pagesize();
    quint32 getImageVxdHeader_lastpagesize();
    quint32 getImageVxdHeader_fixupsize();
    quint32 getImageVxdHeader_fixupsum();
    quint32 getImageVxdHeader_ldrsize();
    quint32 getImageVxdHeader_ldrsum();
    quint32 getImageVxdHeader_objtab();
    quint32 getImageVxdHeader_objcnt();
    quint32 getImageVxdHeader_objmap();
    quint32 getImageVxdHeader_itermap();
    quint32 getImageVxdHeader_rsrctab();
    quint32 getImageVxdHeader_rsrccnt();
    quint32 getImageVxdHeader_restab();
    quint32 getImageVxdHeader_enttab();
    quint32 getImageVxdHeader_dirtab();
    quint32 getImageVxdHeader_dircnt();
    quint32 getImageVxdHeader_fpagetab();
    quint32 getImageVxdHeader_frectab();
    quint32 getImageVxdHeader_impmod();
    quint32 getImageVxdHeader_impmodcnt();
    quint32 getImageVxdHeader_impproc();
    quint32 getImageVxdHeader_pagesum();
    quint32 getImageVxdHeader_datapage();
    quint32 getImageVxdHeader_preload();
    quint32 getImageVxdHeader_nrestab();
    quint32 getImageVxdHeader_cbnrestab();
    quint32 getImageVxdHeader_nressum();
    quint32 getImageVxdHeader_autodata();
    quint32 getImageVxdHeader_debuginfo();
    quint32 getImageVxdHeader_debuglen();
    quint32 getImageVxdHeader_instpreload();
    quint32 getImageVxdHeader_instdemand();
    quint32 getImageVxdHeader_heapsize();

    void setImageVxdHeader_magic(quint16 nValue);
    void setImageVxdHeader_border(quint8 nValue);
    void setImageVxdHeader_worder(quint8 nValue);
    void setImageVxdHeader_level(quint32 nValue);
    void setImageVxdHeader_cpu(quint16 nValue);
    void setImageVxdHeader_os(quint16 nValue);
    void setImageVxdHeader_ver(quint32 nValue);
    void setImageVxdHeader_mflags(quint32 nValue);
    void setImageVxdHeader_mpages(quint32 nValue);
    void setImageVxdHeader_startobj(quint32 nValue);
    void setImageVxdHeader_eip(quint32 nValue);
    void setImageVxdHeader_stackobj(quint32 nValue);
    void setImageVxdHeader_esp(quint32 nValue);
    void setImageVxdHeader_pagesize(quint32 nValue);
    void setImageVxdHeader_lastpagesize(quint32 nValue);
    void setImageVxdHeader_fixupsize(quint32 nValue);
    void setImageVxdHeader_fixupsum(quint32 nValue);
    void setImageVxdHeader_ldrsize(quint32 nValue);
    void setImageVxdHeader_ldrsum(quint32 nValue);
    void setImageVxdHeader_objtab(quint32 nValue);
    void setImageVxdHeader_objcnt(quint32 nValue);
    void setImageVxdHeader_objmap(quint32 nValue);
    void setImageVxdHeader_itermap(quint32 nValue);
    void setImageVxdHeader_rsrctab(quint32 nValue);
    void setImageVxdHeader_rsrccnt(quint32 nValue);
    void setImageVxdHeader_restab(quint32 nValue);
    void setImageVxdHeader_enttab(quint32 nValue);
    void setImageVxdHeader_dirtab(quint32 nValue);
    void setImageVxdHeader_dircnt(quint32 nValue);
    void setImageVxdHeader_fpagetab(quint32 nValue);
    void setImageVxdHeader_frectab(quint32 nValue);
    void setImageVxdHeader_impmod(quint32 nValue);
    void setImageVxdHeader_impmodcnt(quint32 nValue);
    void setImageVxdHeader_impproc(quint32 nValue);
    void setImageVxdHeader_pagesum(quint32 nValue);
    void setImageVxdHeader_datapage(quint32 nValue);
    void setImageVxdHeader_preload(quint32 nValue);
    void setImageVxdHeader_nrestab(quint32 nValue);
    void setImageVxdHeader_cbnrestab(quint32 nValue);
    void setImageVxdHeader_nressum(quint32 nValue);
    void setImageVxdHeader_autodata(quint32 nValue);
    void setImageVxdHeader_debuginfo(quint32 nValue);
    void setImageVxdHeader_debuglen(quint32 nValue);
    void setImageVxdHeader_instpreload(quint32 nValue);
    void setImageVxdHeader_instdemand(quint32 nValue);
    void setImageVxdHeader_heapsize(quint32 nValue);

    XLE_DEF::o32_obj _read_o32_obj(qint64 nOffset);

    XLE_DEF::o16_map _read_o16_map(qint64 nOffset);
    XLE_DEF::o32_map _read_o32_map(qint64 nOffset);

    QList<XLE_DEF::o32_obj> getObjects();
    QList<XLE_DEF::o16_map> getMapsLE();
    QList<XLE_DEF::o32_map> getMapsLX();

    bool isImageVxdHeaderComplete();
    quint32 getImageLXStackSize();  // LX only, 0 for LE

    // L1: physical page layout
    QList<LE_PAGE_RECORD> getPageLayout(PDSTRUCT *pPdStruct = nullptr);
    static QString pageTypeToString(LE_PAGE_TYPE pageType);
    qint64 objectOffsetToFileOffset(QList<LE_PAGE_RECORD> *pListPages, quint32 nObject, quint32 nOffset);  // -1 if not stored linearly

    // L2: module directives (LX) and fixup page table / fixup records
    QList<LE_MODULE_DIRECTIVE_RECORD> getModuleDirectives(PDSTRUCT *pPdStruct = nullptr);
    QList<LE_FIXUP_PAGE_RECORD> getFixupPageTable(PDSTRUCT *pPdStruct = nullptr);
    QList<LE_FIXUP_RECORD> getFixupRecords(PDSTRUCT *pPdStruct = nullptr);
    QList<LE_FIXUP_RECORD> _getFixupRecords(const LE_FIXUP_PAGE_RECORD &fixupPage, PDSTRUCT *pPdStruct);

    // L3: Windows VxD header tail and VxD resource (LE only)
    bool isImageVxdHeaderTailPresent();
    XLE_DEF::IMAGE_VXD_HEADER_TAIL getImageVxdHeaderTail();
    QList<LE_VXD_RESOURCE_RECORD> getVxdResources(PDSTRUCT *pPdStruct = nullptr);

    // L4: page data with EXEPACK1 / EXEPACK2 expansion
    QByteArray getPageData(const LE_PAGE_RECORD &pageRecord, bool bExpand = true, bool *pbIsValid = nullptr);
    QByteArray getObjectData(qint32 nObject, PDSTRUCT *pPdStruct = nullptr);  // nObject is 1-based; expanded pages, cut to o32_size
    static bool expandExepack1(const QByteArray &baSource, QByteArray *pbaResult, qint64 nMaxSize);
    static bool expandExepack2(const QByteArray &baSource, QByteArray *pbaResult, qint64 nMaxSize);

    virtual bool isImportPresent() override;
    virtual bool isResourcesPresent() override;

    virtual QVector<XIMPORT_STRUCT> getImportStructs() override;
    virtual QVector<XRESOURCE_STRUCT> getResourceStructs() override;

    virtual _MEMORY_MAP getMemoryMap(MAPMODE mapMode = MAPMODE_UNKNOWN, PDSTRUCT *pPdStruct = nullptr) override;
    virtual MODE getMode() override;
    virtual QString getArch() override;
    virtual ENDIAN getEndian() override;
    virtual FT getFileType() override;
    virtual qint32 getType() override;
    virtual OSNAME getOsName() override;
    virtual QString getOsVersion() override;
    virtual QString typeIdToString(qint32 nType) override;
    virtual QList<MAPMODE> getMapModesList() override;
    virtual qint64 getImageSize() override;
    virtual XADDR _getEntryPointAddress() override;
    qint64 getModuleAddress();

    static QMap<quint64, QString> getImageLEMagics();
    static QMap<quint64, QString> getImageLEMagicsS();
    static QMap<quint64, QString> getImageLECpusS();
    static QMap<quint64, QString> getImageLEOssS();
    static QMap<quint64, QString> getImageLEMflagsS();

    virtual QString getFileFormatExtsString() override;

    // Data headers/inspection (overrides)
    virtual QString structIDToString(quint32 nID) override;
    virtual QString structIDToFtString(quint32 nID) override;
    virtual quint32 ftStringToStructID(const QString &sFtString) override;
    // virtual QList<DATA_HEADER> getDataHeaders(const DATA_HEADERS_OPTIONS &dataHeadersOptions, PDSTRUCT *pPdStruct) override;

    // File parts (header/segments/overlay)
    virtual QList<XBinary::FPART> getFileParts(quint32 nFileParts, qint32 nLimit = -1, PDSTRUCT *pPdStruct = nullptr) override;
    virtual QList<QString> getSearchSignatures() override;
    virtual XBinary *createInstance(QIODevice *pDevice, bool bIsImage = false, XADDR nModuleAddress = -1) override;

private:
    INTERNAL_INFO m_internalInfo;
};

#endif  // XLE_H
