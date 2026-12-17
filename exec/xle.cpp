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
#include "xle.h"

XLE::XLE(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress) : XMSDOS(pDevice, bIsImage, nModuleAddress)
{
}

bool XLE::isValid(PDSTRUCT *pPdStruct)
{
    Q_UNUSED(pPdStruct)

    bool bResult = false;

    quint16 magic = get_magic();

    if (magic == XMSDOS_DEF::S_IMAGE_DOS_SIGNATURE_MZ) {
        qint64 nImageHeaderOffset = getImageVxdHeaderOffset();

        if ((nImageHeaderOffset >= 0) && _isOffsetValid(nImageHeaderOffset + (qint64)sizeof(quint32) - 1)) {
            quint32 signature = read_uint32(nImageHeaderOffset);

            if ((signature == XLE_DEF::S_IMAGE_VXD_SIGNATURE) || (signature == XLE_DEF::S_IMAGE_LX_SIGNATURE)) {
                bResult = true;
            }
        }
    }

    return bResult;
}

bool XLE::isValid(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress, PDSTRUCT *pPdStruct)
{
    XLE xle(pDevice, bIsImage, nModuleAddress);

    return xle.isValid(pPdStruct);
}

XBinary::MODE XLE::getMode(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress)
{
    XLE xle(pDevice, bIsImage, nModuleAddress);

    return xle.getMode();
}

qint64 XLE::getImageVxdHeaderOffset()
{
    qint64 nResult = get_lfanew();

    if (!_isOffsetValid(nResult)) {
        nResult = -1;
    }

    return nResult;
}

qint64 XLE::getImageVxdHeaderSize()
{
    return sizeof(XLE_DEF::IMAGE_VXD_HEADER);
}

XLE_DEF::IMAGE_VXD_HEADER XLE::getImageVxdHeader()
{
    XLE_DEF::IMAGE_VXD_HEADER result = {};

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        result.e32_magic = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_magic));
        result.e32_border = read_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_border));
        result.e32_worder = read_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_worder));
        result.e32_level = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_level));
        result.e32_cpu = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cpu));
        result.e32_os = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_os));
        result.e32_ver = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ver));
        result.e32_mflags = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mflags));
        result.e32_mpages = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mpages));
        result.e32_startobj = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_startobj));
        result.e32_eip = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_eip));
        result.e32_stackobj = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_stackobj));
        result.e32_esp = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_esp));
        result.e32_pagesize = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesize));
        result.e32_lastpagesize = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_lastpagesize));
        result.e32_fixupsize = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fixupsize));
        result.e32_fixupsum = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fixupsum));
        result.e32_ldrsize = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ldrsize));
        result.e32_ldrsum = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ldrsum));
        result.e32_objtab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objtab));
        result.e32_objcnt = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objcnt));
        result.e32_objmap = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objmap));
        result.e32_itermap = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_itermap));
        result.e32_rsrctab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_rsrctab));
        result.e32_rsrccnt = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_rsrccnt));
        result.e32_restab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_restab));
        result.e32_enttab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_enttab));
        result.e32_dirtab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_dirtab));
        result.e32_dircnt = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_dircnt));
        result.e32_fpagetab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fpagetab));
        result.e32_frectab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_frectab));
        result.e32_impmod = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impmod));
        result.e32_impmodcnt = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impmodcnt));
        result.e32_impproc = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impproc));
        result.e32_pagesum = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesum));
        result.e32_datapage = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_datapage));
        result.e32_preload = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_preload));
        result.e32_nrestab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_nrestab));
        result.e32_cbnrestab = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cbnrestab));
        result.e32_nressum = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_nressum));
        result.e32_autodata = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_autodata));
        result.e32_debuginfo = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_debuginfo));
        result.e32_debuglen = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_debuglen));
        result.e32_instpreload = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_instpreload));
        result.e32_instdemand = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_instdemand));
        result.e32_heapsize = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_heapsize));
    }

    return result;
}

quint16 XLE::getImageVxdHeader_magic()
{
    quint16 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_magic));
    }

    return nResult;
}

quint8 XLE::getImageVxdHeader_border()
{
    quint8 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_border));
    }

    return nResult;
}

quint8 XLE::getImageVxdHeader_worder()
{
    quint8 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_worder));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_level()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_level));
    }

    return nResult;
}

quint16 XLE::getImageVxdHeader_cpu()
{
    quint16 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cpu));
    }

    return nResult;
}

quint16 XLE::getImageVxdHeader_os()
{
    quint16 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_os));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_ver()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ver));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_mflags()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mflags));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_mpages()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mpages));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_startobj()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_startobj));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_eip()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_eip));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_stackobj()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_stackobj));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_esp()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_esp));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_pagesize()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesize));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_lastpagesize()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_lastpagesize));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_fixupsize()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fixupsize));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_fixupsum()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fixupsum));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_ldrsize()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ldrsize));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_ldrsum()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ldrsum));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_objtab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objtab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_objcnt()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objcnt));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_objmap()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objmap));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_itermap()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_itermap));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_rsrctab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_rsrctab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_rsrccnt()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_rsrccnt));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_restab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_restab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_enttab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_enttab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_dirtab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_dirtab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_dircnt()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_dircnt));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_fpagetab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fpagetab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_frectab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_frectab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_impmod()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impmod));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_impmodcnt()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impmodcnt));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_impproc()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impproc));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_pagesum()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesum));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_datapage()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_datapage));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_preload()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_preload));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_nrestab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_nrestab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_cbnrestab()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cbnrestab));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_nressum()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_nressum));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_autodata()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_autodata));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_debuginfo()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_debuginfo));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_debuglen()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_debuglen));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_instpreload()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_instpreload));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_instdemand()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_instdemand));
    }

    return nResult;
}

quint32 XLE::getImageVxdHeader_heapsize()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        nResult = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_heapsize));
    }

    return nResult;
}

void XLE::setImageVxdHeader_magic(quint16 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_magic), nValue);
    }
}

void XLE::setImageVxdHeader_border(quint8 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_border), nValue);
    }
}

void XLE::setImageVxdHeader_worder(quint8 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_worder), nValue);
    }
}

void XLE::setImageVxdHeader_level(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_level), nValue);
    }
}

void XLE::setImageVxdHeader_cpu(quint16 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cpu), nValue);
    }
}

void XLE::setImageVxdHeader_os(quint16 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_os), nValue);
    }
}

void XLE::setImageVxdHeader_ver(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ver), nValue);
    }
}

void XLE::setImageVxdHeader_mflags(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mflags), nValue);
    }
}

void XLE::setImageVxdHeader_mpages(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mpages), nValue);
    }
}

void XLE::setImageVxdHeader_startobj(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_startobj), nValue);
    }
}

void XLE::setImageVxdHeader_eip(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_eip), nValue);
    }
}

void XLE::setImageVxdHeader_stackobj(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_stackobj), nValue);
    }
}

void XLE::setImageVxdHeader_esp(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_esp), nValue);
    }
}

void XLE::setImageVxdHeader_pagesize(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesize), nValue);
    }
}

void XLE::setImageVxdHeader_lastpagesize(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_lastpagesize), nValue);
    }
}

void XLE::setImageVxdHeader_fixupsize(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fixupsize), nValue);
    }
}

void XLE::setImageVxdHeader_fixupsum(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fixupsum), nValue);
    }
}

void XLE::setImageVxdHeader_ldrsize(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ldrsize), nValue);
    }
}

void XLE::setImageVxdHeader_ldrsum(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_ldrsum), nValue);
    }
}

void XLE::setImageVxdHeader_objtab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objtab), nValue);
    }
}

void XLE::setImageVxdHeader_objcnt(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objcnt), nValue);
    }
}

void XLE::setImageVxdHeader_objmap(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objmap), nValue);
    }
}

void XLE::setImageVxdHeader_itermap(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_itermap), nValue);
    }
}

void XLE::setImageVxdHeader_rsrctab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_rsrctab), nValue);
    }
}

void XLE::setImageVxdHeader_rsrccnt(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_rsrccnt), nValue);
    }
}

void XLE::setImageVxdHeader_restab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_restab), nValue);
    }
}

void XLE::setImageVxdHeader_enttab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_enttab), nValue);
    }
}

void XLE::setImageVxdHeader_dirtab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_dirtab), nValue);
    }
}

void XLE::setImageVxdHeader_dircnt(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_dircnt), nValue);
    }
}

void XLE::setImageVxdHeader_fpagetab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_fpagetab), nValue);
    }
}

void XLE::setImageVxdHeader_frectab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_frectab), nValue);
    }
}

void XLE::setImageVxdHeader_impmod(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impmod), nValue);
    }
}

void XLE::setImageVxdHeader_impmodcnt(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impmodcnt), nValue);
    }
}

void XLE::setImageVxdHeader_impproc(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_impproc), nValue);
    }
}

void XLE::setImageVxdHeader_pagesum(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesum), nValue);
    }
}

void XLE::setImageVxdHeader_datapage(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_datapage), nValue);
    }
}

void XLE::setImageVxdHeader_preload(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_preload), nValue);
    }
}

void XLE::setImageVxdHeader_nrestab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_nrestab), nValue);
    }
}

void XLE::setImageVxdHeader_cbnrestab(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cbnrestab), nValue);
    }
}

void XLE::setImageVxdHeader_nressum(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_nressum), nValue);
    }
}

void XLE::setImageVxdHeader_autodata(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_autodata), nValue);
    }
}

void XLE::setImageVxdHeader_debuginfo(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_debuginfo), nValue);
    }
}

void XLE::setImageVxdHeader_debuglen(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_debuglen), nValue);
    }
}

void XLE::setImageVxdHeader_instpreload(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_instpreload), nValue);
    }
}

void XLE::setImageVxdHeader_instdemand(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_instdemand), nValue);
    }
}

void XLE::setImageVxdHeader_heapsize(quint32 nValue)
{
    qint64 nOffset = getImageVxdHeaderOffset();

    if (nOffset != -1) {
        write_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_heapsize), nValue);
    }
}

XLE_DEF::o32_obj XLE::_read_o32_obj(qint64 nOffset)
{
    XLE_DEF::o32_obj result = {};

    result.o32_size = read_uint32(nOffset + offsetof(XLE_DEF::o32_obj, o32_size));
    result.o32_base = read_uint32(nOffset + offsetof(XLE_DEF::o32_obj, o32_base));
    result.o32_flags = read_uint32(nOffset + offsetof(XLE_DEF::o32_obj, o32_flags));
    result.o32_pagemap = read_uint32(nOffset + offsetof(XLE_DEF::o32_obj, o32_pagemap));
    result.o32_mapsize = read_uint32(nOffset + offsetof(XLE_DEF::o32_obj, o32_mapsize));
    result.o32_reserved = read_uint32(nOffset + offsetof(XLE_DEF::o32_obj, o32_reserved));

    return result;
}

XLE_DEF::o16_map XLE::_read_o16_map(qint64 nOffset)
{
    XLE_DEF::o16_map result = {};

    result.o16_pagenum[0] = read_uint8(nOffset + offsetof(XLE_DEF::o16_map, o16_pagenum) + 0);
    result.o16_pagenum[1] = read_uint8(nOffset + offsetof(XLE_DEF::o16_map, o16_pagenum) + 1);
    result.o16_pagenum[2] = read_uint8(nOffset + offsetof(XLE_DEF::o16_map, o16_pagenum) + 2);
    result.o16_pageflags = read_uint8(nOffset + offsetof(XLE_DEF::o16_map, o16_pageflags));

    return result;
}

XLE_DEF::o32_map XLE::_read_o32_map(qint64 nOffset)
{
    XLE_DEF::o32_map result = {};

    result.o32_pagedataoffset = read_uint32(nOffset + offsetof(XLE_DEF::o32_map, o32_pagedataoffset));
    result.o32_pagesize = read_uint16(nOffset + offsetof(XLE_DEF::o32_map, o32_pagesize));
    result.o32_pageflags = read_uint16(nOffset + offsetof(XLE_DEF::o32_map, o32_pageflags));

    return result;
}

QList<XLE_DEF::o32_obj> XLE::getObjects()
{
    QList<XLE_DEF::o32_obj> listResult;

    qint64 nHeaderOffset = getImageVxdHeaderOffset();
    if (nHeaderOffset < 0) {
        return listResult;
    }

    quint32 nObjTab = getImageVxdHeader_objtab();
    if (nObjTab > (quint64)(LLONG_MAX - nHeaderOffset)) {
        return listResult;
    }

    qint64 nObjOffset = nHeaderOffset + (qint64)nObjTab;
    if (!_isOffsetValid(nObjOffset)) {
        return listResult;
    }

    qint64 nImageSize = getSize();
    qint64 nMaxObjectsBySize = 0;
    const qint64 nObjectSize = (qint64)sizeof(XLE_DEF::o32_obj);
    if ((nObjOffset <= nImageSize) && ((nImageSize - nObjOffset) >= nObjectSize)) {
        nMaxObjectsBySize = (nImageSize - nObjOffset) / nObjectSize;
    }

    quint32 nNumberOfObjects = getImageVxdHeader_objcnt();

    if (nMaxObjectsBySize > 0) {
        nNumberOfObjects = qMin(nNumberOfObjects, (quint32)0x4000);
        nNumberOfObjects = qMin<quint32>(nNumberOfObjects, (quint32)qMin<qint64>(nMaxObjectsBySize, (qint64)INT32_MAX));
    } else {
        nNumberOfObjects = 0;
    }

    for (quint32 i = 0; i < nNumberOfObjects; i++) {
        XLE_DEF::o32_obj record = _read_o32_obj(nObjOffset);

        listResult.append(record);

        nObjOffset += sizeof(XLE_DEF::o32_obj);
    }

    return listResult;
}

QList<XLE_DEF::o16_map> XLE::getMapsLE()
{
    QList<XLE_DEF::o16_map> listResult;

    qint64 nHeaderOffset = getImageVxdHeaderOffset();
    if (nHeaderOffset < 0) {
        return listResult;
    }

    quint32 nObjMap = getImageVxdHeader_objmap();
    if (nObjMap > (quint64)(LLONG_MAX - nHeaderOffset)) {
        return listResult;
    }

    qint64 nMapOffset = nHeaderOffset + (qint64)nObjMap;
    quint32 nNumberOfMaps = getImageVxdHeader_mpages();
    if (!_isOffsetValid(nMapOffset)) {
        return listResult;
    }

    qint64 nImageSize = getSize();
    qint64 nMaxMapsBySize = 0;
    if (nImageSize - nMapOffset >= (qint64)sizeof(XLE_DEF::o16_map)) {
        nMaxMapsBySize = (nImageSize - nMapOffset) / sizeof(XLE_DEF::o16_map);
    }
    nNumberOfMaps = qMin(nNumberOfMaps, (quint32)qMin<qint64>(nMaxMapsBySize, (qint64)UINT32_MAX));

    for (quint32 i = 0; i < nNumberOfMaps; i++) {
        XLE_DEF::o16_map record = _read_o16_map(nMapOffset);

        listResult.append(record);

        nMapOffset += sizeof(XLE_DEF::o16_map);
    }

    return listResult;
}

QList<XLE_DEF::o32_map> XLE::getMapsLX()
{
    QList<XLE_DEF::o32_map> listResult;

    qint64 nHeaderOffset = getImageVxdHeaderOffset();
    if (nHeaderOffset < 0) {
        return listResult;
    }

    quint32 nObjMap = getImageVxdHeader_objmap();
    if (nObjMap > (quint64)(LLONG_MAX - nHeaderOffset)) {
        return listResult;
    }

    qint64 nMapOffset = nHeaderOffset + (qint64)nObjMap;
    quint32 nNumberOfMaps = getImageVxdHeader_mpages();
    if (!_isOffsetValid(nMapOffset)) {
        return listResult;
    }

    qint64 nImageSize = getSize();
    qint64 nMaxMapsBySize = 0;
    if (nImageSize - nMapOffset >= (qint64)sizeof(XLE_DEF::o32_map)) {
        nMaxMapsBySize = (nImageSize - nMapOffset) / sizeof(XLE_DEF::o32_map);
    }
    nNumberOfMaps = qMin(nNumberOfMaps, (quint32)qMin<qint64>(nMaxMapsBySize, (qint64)UINT32_MAX));

    for (quint32 i = 0; i < nNumberOfMaps; i++) {
        XLE_DEF::o32_map record = _read_o32_map(nMapOffset);

        listResult.append(record);

        nMapOffset += sizeof(XLE_DEF::o32_map);
    }

    return listResult;
}

bool XLE::isImageVxdHeaderComplete()
{
    qint64 nOffset = getImageVxdHeaderOffset();

    return (nOffset != -1) && checkOffsetSize(nOffset, (qint64)sizeof(XLE_DEF::IMAGE_VXD_HEADER));
}

quint32 XLE::getImageLXStackSize()
{
    quint32 nResult = 0;

    qint64 nOffset = getImageVxdHeaderOffset();

    if ((nOffset != -1) && isLX() && checkOffsetSize(nOffset + XLE_DEF::S_IMAGE_LX_STACKSIZE_OFFSET, 4)) {
        nResult = read_uint32(nOffset + XLE_DEF::S_IMAGE_LX_STACKSIZE_OFFSET);
    }

    return nResult;
}

QList<XLE::LE_PAGE_RECORD> XLE::getPageLayout(PDSTRUCT *pPdStruct)
{
    QList<LE_PAGE_RECORD> listResult;

    if (!isImageVxdHeaderComplete()) {
        return listResult;
    }

    qint64 nHeaderOffset = getImageVxdHeaderOffset();
    XLE_DEF::IMAGE_VXD_HEADER header = getImageVxdHeader();
    bool bIsLE = isLE();
    qint64 nTotal = getSize();
    qint64 nEntrySize = bIsLE ? (qint64)sizeof(XLE_DEF::o16_map) : (qint64)sizeof(XLE_DEF::o32_map);
    qint64 nMapOffset = nHeaderOffset + (qint64)header.e32_objmap;
    qint64 nNumberOfMaps = header.e32_mpages;

    if (!_isOffsetValid(nMapOffset)) {
        nNumberOfMaps = 0;
    } else {
        nNumberOfMaps = qMin(nNumberOfMaps, (nTotal - nMapOffset) / nEntrySize);
    }

    qint64 nPageSize = header.e32_pagesize;
    quint32 nPageShift = bIsLE ? 0 : (header.e32_lastpagesize & 31);  // LX: e32_pageshift
    qint64 nDataPage = header.e32_datapage;

    QList<XLE_DEF::o32_obj> listObjects = getObjects();
    qint32 nGuard = 0;
    // The objects of a valid file use disjoint ranges of the page map, so there are never more page records than
    // map entries in the file; overlapping ranges (damaged object table) would multiply them
    qint32 nMaxRecords = (qint32)qMin<qint64>(nNumberOfMaps, 0x100000);

    for (qint32 i = 0; (i < listObjects.count()) && isPdStructNotCanceled(pPdStruct); i++) {
        const XLE_DEF::o32_obj &object = listObjects.at(i);

        if (object.o32_pagemap == 0) {
            continue;
        }

        for (quint32 j = 0; (j < object.o32_mapsize) && (nGuard < nMaxRecords); j++) {
            qint64 nMapIndex = (qint64)object.o32_pagemap + j;  // 1-based

            if (nMapIndex > nNumberOfMaps) {
                break;
            }

            nGuard++;

            LE_PAGE_RECORD record = {};
            record.nObject = i + 1;
            record.nObjectPage = j;
            record.nMapIndex = (quint32)nMapIndex;
            record.nMapOffset = nMapOffset + (nMapIndex - 1) * nEntrySize;
            record.nAddress = (XADDR)object.o32_base + (XADDR)j * (XADDR)nPageSize;
            record.nFileOffset = -1;

            qint64 nLogicalSize = (qint64)object.o32_size - (qint64)j * nPageSize;
            record.nLogicalSize = qBound((qint64)0, nLogicalSize, nPageSize);

            qint64 nFileOffset = -1;
            qint64 nFileSize = 0;

            if (bIsLE) {
                XLE_DEF::o16_map map = _read_o16_map(record.nMapOffset);
                quint32 nPageNumber = map.o16_pagenum[2] + ((quint32)map.o16_pagenum[1] << 8) + ((quint32)map.o16_pagenum[0] << 16);
                record.nRawOffset = nPageNumber;
                record.nRawSize = 0;
                record.nRawFlags = map.o16_pageflags;
                record.pageType = (map.o16_pageflags <= XLE_DEF::S_PAGE_RANGE) ? (LE_PAGE_TYPE)map.o16_pageflags : LE_PAGE_TYPE_UNKNOWN;

                if (((record.pageType == LE_PAGE_TYPE_LEGAL) || (record.pageType == LE_PAGE_TYPE_ITERATED)) && (nPageNumber != 0) && (nPageSize > 0)) {
                    nFileOffset = nDataPage + (qint64)(nPageNumber - 1) * nPageSize;
                    nFileSize = (nPageNumber == header.e32_mpages) ? (qint64)header.e32_lastpagesize : nPageSize;
                }
            } else {
                XLE_DEF::o32_map map = _read_o32_map(record.nMapOffset);
                record.nRawOffset = map.o32_pagedataoffset;
                record.nRawSize = map.o32_pagesize;
                record.nRawFlags = map.o32_pageflags;
                record.pageType = (map.o32_pageflags <= XLE_DEF::S_PAGE_ITERDATA2) ? (LE_PAGE_TYPE)map.o32_pageflags : LE_PAGE_TYPE_UNKNOWN;

                if (((record.pageType == LE_PAGE_TYPE_LEGAL) || (record.pageType == LE_PAGE_TYPE_ITERATED) || (record.pageType == LE_PAGE_TYPE_COMPRESSED)) &&
                    (map.o32_pagesize != 0)) {
                    nFileOffset = nDataPage + (qint64)(((quint64)map.o32_pagedataoffset) << nPageShift);
                    nFileSize = map.o32_pagesize;
                }
            }

            if (nFileOffset != -1) {
                record.nFileOffset = nFileOffset;

                if ((nFileOffset >= 0) && (nFileOffset < nTotal)) {
                    record.nFileSize = qMin(nFileSize, nTotal - nFileOffset);
                }

                record.bIsFileBacked = (record.nFileSize > 0);
            }

            listResult.append(record);
        }
    }

    return listResult;
}

QString XLE::pageTypeToString(LE_PAGE_TYPE pageType)
{
    QString sResult = "Unknown";

    switch (pageType) {
        case LE_PAGE_TYPE_LEGAL: sResult = "Legal"; break;
        case LE_PAGE_TYPE_ITERATED: sResult = "Iterated"; break;
        case LE_PAGE_TYPE_INVALID: sResult = "Invalid"; break;
        case LE_PAGE_TYPE_ZEROFILLED: sResult = "Zero-filled"; break;
        case LE_PAGE_TYPE_RANGE: sResult = "Range"; break;
        case LE_PAGE_TYPE_COMPRESSED: sResult = "Compressed"; break;
        case LE_PAGE_TYPE_UNKNOWN: sResult = "Unknown"; break;
    }

    return sResult;
}

qint64 XLE::objectOffsetToFileOffset(QList<LE_PAGE_RECORD> *pListPages, quint32 nObject, quint32 nOffset)
{
    // By object number, not by address: OS/2 resource objects all have o32_base 0
    qint64 nResult = -1;

    if (!pListPages) {
        return nResult;
    }

    qint64 nPageSize = getImageVxdHeader_pagesize();

    if (nPageSize <= 0) {
        return nResult;
    }

    quint32 nObjectPage = (quint32)(nOffset / nPageSize);
    qint64 nDelta = nOffset % nPageSize;

    for (qint32 i = 0; i < pListPages->count(); i++) {
        const LE_PAGE_RECORD &record = pListPages->at(i);

        if ((record.nObject == nObject) && (record.nObjectPage == nObjectPage)) {
            if ((record.pageType == LE_PAGE_TYPE_LEGAL) && record.bIsFileBacked && (nDelta < record.nFileSize)) {
                nResult = record.nFileOffset + nDelta;
            }

            break;
        }
    }

    return nResult;
}

QList<XLE::LE_MODULE_DIRECTIVE_RECORD> XLE::getModuleDirectives(PDSTRUCT *pPdStruct)
{
    QList<LE_MODULE_DIRECTIVE_RECORD> listResult;

    if (!isImageVxdHeaderComplete()) {
        return listResult;
    }

    qint64 nHeaderOffset = getImageVxdHeaderOffset();
    quint32 nDirTab = getImageVxdHeader_dirtab();
    qint64 nCount = qMin<qint64>(getImageVxdHeader_dircnt(), 0x10000);

    if ((nDirTab == 0) || (nCount == 0)) {
        return listResult;
    }

    qint64 nOffset = nHeaderOffset + (qint64)nDirTab;

    if (!_isOffsetValid(nOffset)) {
        return listResult;
    }

    nCount = qMin(nCount, (getSize() - nOffset) / (qint64)sizeof(XLE_DEF::e32_dir));

    for (qint64 i = 0; (i < nCount) && isPdStructNotCanceled(pPdStruct); i++) {
        LE_MODULE_DIRECTIVE_RECORD record = {};
        record.nOffset = nOffset + i * (qint64)sizeof(XLE_DEF::e32_dir);
        record.directive.dir_number = read_uint16(record.nOffset + offsetof(XLE_DEF::e32_dir, dir_number));
        record.directive.dir_length = read_uint16(record.nOffset + offsetof(XLE_DEF::e32_dir, dir_length));
        record.directive.dir_offset = read_uint32(record.nOffset + offsetof(XLE_DEF::e32_dir, dir_offset));
        record.bIsResident = (record.directive.dir_number & XLE_DEF::S_DIRECTIVE_RESIDENT) != 0;

        listResult.append(record);
    }

    return listResult;
}

QList<XLE::LE_FIXUP_PAGE_RECORD> XLE::getFixupPageTable(PDSTRUCT *pPdStruct)
{
    QList<LE_FIXUP_PAGE_RECORD> listResult;

    if (!isImageVxdHeaderComplete()) {
        return listResult;
    }

    qint64 nHeaderOffset = getImageVxdHeaderOffset();
    quint32 nFPageTab = getImageVxdHeader_fpagetab();
    quint32 nFRecTab = getImageVxdHeader_frectab();

    if (nFPageTab == 0) {
        return listResult;
    }

    qint64 nOffset = nHeaderOffset + (qint64)nFPageTab;

    if (!_isOffsetValid(nOffset)) {
        return listResult;
    }

    // One entry per page plus the end entry
    qint64 nCount = (qint64)getImageVxdHeader_mpages() + 1;
    nCount = qMin(nCount, (getSize() - nOffset) / 4);
    nCount = qMin(nCount, (qint64)0x100000);

    QList<quint32> listValues;

    for (qint64 i = 0; (i < nCount) && isPdStructNotCanceled(pPdStruct); i++) {
        listValues.append(read_uint32(nOffset + i * 4));
    }

    qint64 nRecordTableOffset = nHeaderOffset + (qint64)nFRecTab;

    for (qint32 i = 0; i < listValues.count(); i++) {
        LE_FIXUP_PAGE_RECORD record = {};
        record.nOffset = nOffset + (qint64)i * 4;
        record.nPage = i + 1;
        record.nValue = listValues.at(i);
        record.nRecordsOffset = nRecordTableOffset + (qint64)record.nValue;

        if ((i + 1) < listValues.count()) {
            quint32 nNext = listValues.at(i + 1);

            if (nNext > record.nValue) {
                record.nRecordsSize = (qint64)(nNext - record.nValue);
            }
        }

        listResult.append(record);
    }

    return listResult;
}

QList<XLE::LE_FIXUP_RECORD> XLE::_getFixupRecords(const LE_FIXUP_PAGE_RECORD &fixupPage, PDSTRUCT *pPdStruct)
{
    QList<LE_FIXUP_RECORD> listResult;

    qint64 nTotal = getSize();
    qint64 nOffset = fixupPage.nRecordsOffset;

    if ((fixupPage.nRecordsSize <= 0) || (nOffset < 0) || (nOffset >= nTotal)) {
        return listResult;
    }

    qint64 nEnd = nOffset + qMin(fixupPage.nRecordsSize, nTotal - nOffset);
    QByteArray baData = read_array(nOffset, nEnd - nOffset);
    const quint8 *pData = (const quint8 *)baData.constData();
    qint64 nSize = baData.size();
    qint64 nPos = 0;
    qint32 nGuard = 0;

    while ((nPos < nSize) && (nGuard++ < 0x100000) && isPdStructNotCanceled(pPdStruct)) {
        qint64 p = nPos;

        if ((nSize - p) < 2) {
            break;
        }

        LE_FIXUP_RECORD record = {};
        record.nOffset = nOffset + nPos;
        record.nPage = fixupPage.nPage;
        record.nSource = pData[p];
        record.nFlags = pData[p + 1];
        record.nSourceType = record.nSource & XLE_DEF::S_NRSTYP;
        record.nTargetType = record.nFlags & XLE_DEF::S_NRRTYP;
        p += 2;

        bool bList = (record.nSource & XLE_DEF::S_NRCHAIN) != 0;
        quint8 nSourceCount = 1;

        if (bList) {
            if ((nSize - p) < 1) {
                break;
            }

            nSourceCount = pData[p];
            p += 1;
        } else {
            if ((nSize - p) < 2) {
                break;
            }

            record.nSourceOffset = (qint16)(pData[p] | (pData[p + 1] << 8));
            p += 2;
        }

        qint64 nObjModSize = (record.nFlags & XLE_DEF::S_NR16OBJMOD) ? 2 : 1;
        qint64 nTargetSize = 0;

        if (record.nTargetType == XLE_DEF::S_NRRINT) {
            if (record.nSourceType != XLE_DEF::S_NRSSEG) {
                nTargetSize = (record.nFlags & XLE_DEF::S_NR32BITOFF) ? 4 : 2;
            }
        } else if (record.nTargetType == XLE_DEF::S_NRRORD) {
            if (record.nFlags & XLE_DEF::S_NR8BITORD) {
                nTargetSize = 1;
            } else {
                nTargetSize = (record.nFlags & XLE_DEF::S_NR32BITOFF) ? 4 : 2;
            }
        } else if (record.nTargetType == XLE_DEF::S_NRRNAM) {
            nTargetSize = (record.nFlags & XLE_DEF::S_NR32BITOFF) ? 4 : 2;
        }

        qint64 nAdditiveSize = 0;

        if (record.nFlags & XLE_DEF::S_NRADD) {
            nAdditiveSize = (record.nFlags & XLE_DEF::S_NR32BITADD) ? 4 : 2;
        }

        qint64 nListSize = bList ? ((qint64)nSourceCount * 2) : 0;

        if ((nSize - p) < (nObjModSize + nTargetSize + nAdditiveSize + nListSize)) {
            break;
        }

        record.nObjectOrModule = (nObjModSize == 2) ? (quint16)(pData[p] | (pData[p + 1] << 8)) : pData[p];
        p += nObjModSize;

        if (nTargetSize == 1) {
            record.nTarget = pData[p];
        } else if (nTargetSize == 2) {
            record.nTarget = (quint32)(pData[p] | (pData[p + 1] << 8));
        } else if (nTargetSize == 4) {
            record.nTarget = (quint32)pData[p] | ((quint32)pData[p + 1] << 8) | ((quint32)pData[p + 2] << 16) | ((quint32)pData[p + 3] << 24);
        }

        p += nTargetSize;

        if (nAdditiveSize == 2) {
            record.nAdditive = (quint32)(pData[p] | (pData[p + 1] << 8));
        } else if (nAdditiveSize == 4) {
            record.nAdditive = (quint32)pData[p] | ((quint32)pData[p + 1] << 8) | ((quint32)pData[p + 2] << 16) | ((quint32)pData[p + 3] << 24);
        }

        p += nAdditiveSize;

        if (bList) {
            for (quint8 k = 0; k < nSourceCount; k++) {
                record.listSourceOffsets.append((qint16)(pData[p] | (pData[p + 1] << 8)));
                p += 2;
            }

            if (!record.listSourceOffsets.isEmpty()) {
                record.nSourceOffset = record.listSourceOffsets.at(0);
            }
        } else {
            record.listSourceOffsets.append(record.nSourceOffset);
        }

        record.nSize = p - nPos;
        listResult.append(record);

        nPos = p;
    }

    return listResult;
}

QList<XLE::LE_FIXUP_RECORD> XLE::getFixupRecords(PDSTRUCT *pPdStruct)
{
    QList<LE_FIXUP_RECORD> listResult;

    QList<LE_FIXUP_PAGE_RECORD> listPages = getFixupPageTable(pPdStruct);
    // A fixup record has at least 4 bytes and the records of different pages never share bytes in a valid file:
    // more records than file size / 4 means overlapping page ranges (damaged file)
    qint32 nMaxRecords = (qint32)qMin<qint64>(getSize() / 4, 0x400000);

    for (qint32 i = 0; (i < listPages.count()) && isPdStructNotCanceled(pPdStruct); i++) {
        listResult.append(_getFixupRecords(listPages.at(i), pPdStruct));

        if (listResult.count() >= nMaxRecords) {
            while (listResult.count() > nMaxRecords) {
                listResult.removeLast();
            }

            break;
        }
    }

    return listResult;
}

bool XLE::isImageVxdHeaderTailPresent()
{
    // Only Windows VxDs (LE, OS = Windows 386) carry these fields; in LX the area is e32_stacksize + reserved
    qint64 nOffset = getImageVxdHeaderOffset();

    return (nOffset != -1) && isLE() && (getImageVxdHeader_os() == 4) &&
           checkOffsetSize(nOffset + XLE_DEF::S_IMAGE_VXD_HEADER_TAIL_OFFSET, (qint64)sizeof(XLE_DEF::IMAGE_VXD_HEADER_TAIL));
}

XLE_DEF::IMAGE_VXD_HEADER_TAIL XLE::getImageVxdHeaderTail()
{
    XLE_DEF::IMAGE_VXD_HEADER_TAIL result = {};

    if (isImageVxdHeaderTailPresent()) {
        qint64 nOffset = getImageVxdHeaderOffset() + XLE_DEF::S_IMAGE_VXD_HEADER_TAIL_OFFSET;

        for (qint32 i = 0; i < 12; i++) {
            result.e32_res3[i] = read_uint8(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER_TAIL, e32_res3) + i);
        }

        result.e32_winresoff = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER_TAIL, e32_winresoff));
        result.e32_winreslen = read_uint32(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER_TAIL, e32_winreslen));
        result.e32_devid = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER_TAIL, e32_devid));
        result.e32_ddkver = read_uint16(nOffset + offsetof(XLE_DEF::IMAGE_VXD_HEADER_TAIL, e32_ddkver));
    }

    return result;
}

QList<XLE::LE_VXD_RESOURCE_RECORD> XLE::getVxdResources(PDSTRUCT *pPdStruct)
{
    QList<LE_VXD_RESOURCE_RECORD> listResult;

    if (!isImageVxdHeaderTailPresent()) {
        return listResult;
    }

    XLE_DEF::IMAGE_VXD_HEADER_TAIL tail = getImageVxdHeaderTail();
    qint64 nTotal = getSize();
    qint64 nOffset = tail.e32_winresoff;

    if ((tail.e32_winreslen == 0) || !_isOffsetValid(nOffset)) {
        return listResult;
    }

    qint64 nEnd = nOffset + qMin((qint64)tail.e32_winreslen, nTotal - nOffset);
    QByteArray baData = read_array(nOffset, nEnd - nOffset);
    const quint8 *pData = (const quint8 *)baData.constData();
    qint64 nSize = baData.size();
    qint64 nPos = 0;
    qint32 nGuard = 0;

    // 16-bit .RES style headers: type (0xFF + WORD id, or zero-terminated name), name (same), WORD flags, DWORD size, data
    while ((nPos < nSize) && (nGuard++ < 0x1000) && isPdStructNotCanceled(pPdStruct)) {
        LE_VXD_RESOURCE_RECORD record = {};
        record.nOffset = nOffset + nPos;
        qint64 p = nPos;
        bool bValid = true;

        for (qint32 k = 0; (k < 2) && bValid; k++) {
            quint16 nID = 0;
            QString sName;

            if ((nSize - p) < 1) {
                bValid = false;
            } else if (pData[p] == 0xFF) {
                if ((nSize - p) < 3) {
                    bValid = false;
                } else {
                    nID = (quint16)(pData[p + 1] | (pData[p + 2] << 8));
                    p += 3;
                }
            } else {
                qint64 nStart = p;

                while ((p < nSize) && (pData[p] != 0)) {
                    p++;
                }

                if (p >= nSize) {
                    bValid = false;
                } else {
                    sName = QString::fromLatin1((const char *)(pData + nStart), (qint32)(p - nStart));
                    p++;
                }
            }

            if (k == 0) {
                record.nTypeID = nID;
                record.sType = sName;
            } else {
                record.nNameID = nID;
                record.sName = sName;
            }
        }

        if (!bValid || ((nSize - p) < 6)) {
            break;
        }

        record.nFlags = (quint16)(pData[p] | (pData[p + 1] << 8));
        quint32 nDataSize = (quint32)pData[p + 2] | ((quint32)pData[p + 3] << 8) | ((quint32)pData[p + 4] << 16) | ((quint32)pData[p + 5] << 24);
        p += 6;

        if ((qint64)nDataSize > (nSize - p)) {
            break;
        }

        record.nDataOffset = nOffset + p;
        record.nDataSize = nDataSize;
        listResult.append(record);

        nPos = p + nDataSize;
    }

    return listResult;
}

QByteArray XLE::getPageData(const LE_PAGE_RECORD &pageRecord, bool bExpand, bool *pbIsValid)
{
    QByteArray baResult;
    bool bValid = false;

    QByteArray baRaw;

    if (pageRecord.bIsFileBacked) {
        baRaw = read_array(pageRecord.nFileOffset, pageRecord.nFileSize);
    }

    if (!bExpand) {
        baResult = baRaw;
        bValid = pageRecord.bIsFileBacked;
    } else {
        qint64 nPageSize = getImageVxdHeader_pagesize();

        if ((nPageSize > 0) && (nPageSize <= 0x100000)) {
            if (pageRecord.pageType == LE_PAGE_TYPE_LEGAL) {
                baResult = baRaw.left((qint32)nPageSize);
                bValid = true;
            } else if (pageRecord.pageType == LE_PAGE_TYPE_ITERATED) {
                bValid = expandExepack1(baRaw, &baResult, nPageSize);
            } else if (pageRecord.pageType == LE_PAGE_TYPE_COMPRESSED) {
                bValid = expandExepack2(baRaw, &baResult, nPageSize);
            } else if (pageRecord.pageType == LE_PAGE_TYPE_ZEROFILLED) {
                bValid = true;
            }

            if (bValid || (pageRecord.pageType == LE_PAGE_TYPE_ITERATED) || (pageRecord.pageType == LE_PAGE_TYPE_COMPRESSED)) {
                if (baResult.size() > nPageSize) {
                    baResult.resize((qint32)nPageSize);
                }

                if (baResult.size() < nPageSize) {
                    baResult.append(QByteArray((qint32)(nPageSize - baResult.size()), 0));
                }
            }
        }
    }

    if (pbIsValid) {
        *pbIsValid = bValid;
    }

    return baResult;
}

QByteArray XLE::getObjectData(qint32 nObject, PDSTRUCT *pPdStruct)
{
    QByteArray baResult;

    QList<XLE_DEF::o32_obj> listObjects = getObjects();

    if ((nObject < 1) || (nObject > listObjects.count())) {
        return baResult;
    }

    qint64 nPageSize = getImageVxdHeader_pagesize();

    if ((nPageSize <= 0) || (nPageSize > 0x100000)) {
        return baResult;
    }

    qint64 nObjectSize = qMin<qint64>(listObjects.at(nObject - 1).o32_size, 0x4000000);
    QList<LE_PAGE_RECORD> listPages = getPageLayout(pPdStruct);

    for (qint32 i = 0; (i < listPages.count()) && isPdStructNotCanceled(pPdStruct); i++) {
        const LE_PAGE_RECORD &record = listPages.at(i);

        if (record.nObject != (quint32)nObject) {
            continue;
        }

        if (baResult.size() >= nObjectSize) {
            break;
        }

        QByteArray baPage = getPageData(record, true);

        if (baPage.size() < nPageSize) {
            baPage.append(QByteArray((qint32)(nPageSize - baPage.size()), 0));
        }

        baResult.append(baPage);
    }

    if (baResult.size() > nObjectSize) {
        baResult.resize((qint32)nObjectSize);
    }

    return baResult;
}

bool XLE::expandExepack1(const QByteArray &baSource, QByteArray *pbaResult, qint64 nMaxSize)
{
    // Iterated records: WORD number of iterations, WORD number of bytes, data; until the end of the page data
    if (!pbaResult) {
        return false;
    }

    pbaResult->clear();

    const quint8 *pData = (const quint8 *)baSource.constData();
    qint64 nSize = baSource.size();
    qint64 nPos = 0;

    while ((nSize - nPos) >= 4) {
        quint16 nIterations = (quint16)(pData[nPos] | (pData[nPos + 1] << 8));
        quint16 nLength = (quint16)(pData[nPos + 2] | (pData[nPos + 3] << 8));
        nPos += 4;

        if ((nSize - nPos) < nLength) {
            return false;
        }

        if ((qint64)nIterations * nLength > (nMaxSize - pbaResult->size())) {
            return false;
        }

        for (quint16 i = 0; i < nIterations; i++) {
            pbaResult->append((const char *)(pData + nPos), nLength);
        }

        nPos += nLength;
    }

    return (nPos == nSize);
}

bool XLE::expandExepack2(const QByteArray &baSource, QByteArray *pbaResult, qint64 nMaxSize)
{
    // EXEPACK2: the two low bits of the first byte select the token
    //   00: b != 0: (b >> 2) literal bytes; b == 0: next byte = count (0 = end), then one fill byte
    //   01: WORD: literal count (bits 2-3), then copy length (bits 4-6) + 3 from distance (bits 7-15)
    //   10: WORD: copy length (bits 2-3) + 3 from distance (bits 4-15)
    //   11: 24 bits: literal count (bits 2-5), copy length (bits 6-11) from distance (bits 12-23)
    if (!pbaResult) {
        return false;
    }

    pbaResult->clear();

    const quint8 *pData = (const quint8 *)baSource.constData();
    qint64 nSize = baSource.size();
    qint64 nPos = 0;
    QByteArray &baDst = *pbaResult;

    while (nPos < nSize) {
        quint8 nByte = pData[nPos];
        quint8 nType = nByte & 3;
        qint64 nLiteral = 0;
        qint64 nLiteralOffset = 0;
        qint64 nCopyLength = 0;
        qint64 nDistance = 0;

        if (nType == 0) {
            if (nByte == 0) {
                if (((nSize - nPos) < 2) || (pData[nPos + 1] == 0)) {
                    break;  // end of page data
                }

                if ((nSize - nPos) < 3) {
                    return false;
                }

                qint64 nCount = pData[nPos + 1];

                if (nCount > (nMaxSize - baDst.size())) {
                    return false;
                }

                baDst.append(QByteArray((qint32)nCount, (char)pData[nPos + 2]));
                nPos += 3;
                continue;
            }

            nLiteral = nByte >> 2;
            nLiteralOffset = nPos + 1;
            nPos += 1 + nLiteral;
        } else if (nType == 1) {
            if ((nSize - nPos) < 2) {
                return false;
            }

            quint32 nWord = pData[nPos] | ((quint32)pData[nPos + 1] << 8);
            nLiteral = (nWord >> 2) & 3;
            nCopyLength = ((nWord >> 4) & 7) + 3;
            nDistance = (nWord >> 7) & 0x1FF;
            nLiteralOffset = nPos + 2;
            nPos += 2 + nLiteral;
        } else if (nType == 2) {
            if ((nSize - nPos) < 2) {
                return false;
            }

            quint32 nWord = pData[nPos] | ((quint32)pData[nPos + 1] << 8);
            nCopyLength = ((nWord >> 2) & 3) + 3;
            nDistance = (nWord >> 4) & 0xFFF;
            nPos += 2;
        } else {
            if ((nSize - nPos) < 3) {
                return false;
            }

            quint32 nWord = pData[nPos] | ((quint32)pData[nPos + 1] << 8) | ((quint32)pData[nPos + 2] << 16);
            nLiteral = (nWord >> 2) & 0xF;
            nCopyLength = (nWord >> 6) & 0x3F;
            nDistance = (nWord >> 12) & 0xFFF;
            nLiteralOffset = nPos + 3;
            nPos += 3 + nLiteral;
        }

        if (nPos > nSize) {
            return false;
        }

        if ((nLiteral + nCopyLength) > (nMaxSize - baDst.size())) {
            return false;
        }

        if (nLiteral) {
            baDst.append((const char *)(pData + nLiteralOffset), (qint32)nLiteral);
        }

        if (nCopyLength) {
            if ((nDistance == 0) || (nDistance > baDst.size())) {
                return false;
            }

            // Byte by byte: the source may overlap the bytes being written
            for (qint64 i = 0; i < nCopyLength; i++) {
                baDst.append(baDst.at((qint32)(baDst.size() - nDistance)));
            }
        }
    }

    return true;
}

bool XLE::isImportPresent()
{
    return !getImportStructs().isEmpty();
}

bool XLE::isResourcesPresent()
{
    return !getResourceStructs().isEmpty();
}

QVector<XBinary::XIMPORT_STRUCT> XLE::getImportStructs()
{
    QVector<XIMPORT_STRUCT> listResult;
    const quint32 nCount = qMin<quint32>(getImageVxdHeader_impmodcnt(), 0x10000);
    const qint64 nHeaderOffset = getImageVxdHeaderOffset();

    if ((nCount == 0) || (nHeaderOffset < 0)) {
        return listResult;
    }

    qint64 nCurrentOffset = nHeaderOffset + getImageVxdHeader_impmod();

    for (quint32 i = 0; (i < nCount) && checkOffsetSize(nCurrentOffset, 1); ++i) {
        const quint8 nLength = read_uint8(nCurrentOffset);
        if (!checkOffsetSize(nCurrentOffset + 1, nLength)) {
            break;
        }

        XIMPORT_STRUCT record = {};
        record.nOffset = nCurrentOffset;
        record.nSize = 1 + nLength;
        record.nAddress = (XADDR)-1;
        // Up to the first zero byte, as QString::fromLatin1(QByteArray) does with Qt 5 (Qt 6 keeps the rest)
        QByteArray baName = read_array(nCurrentOffset + 1, nLength);
        record.sLibrary = QString::fromLatin1(baName.constData(), (qint32)qstrnlen(baName.constData(), (size_t)baName.size()));
        record.nOrdinal = -1;
        listResult.append(record);

        nCurrentOffset += 1 + nLength;
    }

    return listResult;
}

QVector<XBinary::XRESOURCE_STRUCT> XLE::getResourceStructs()
{
    QVector<XRESOURCE_STRUCT> listResult;
    const quint32 nCount = qMin<quint32>(getImageVxdHeader_rsrccnt(), 0x10000);
    const qint64 nHeaderOffset = getImageVxdHeaderOffset();
    const qint64 nRecordSize = 14;  // LX/LE rsrc: type, name, size, object, offset

    if ((nCount == 0) || (nHeaderOffset < 0)) {
        return listResult;
    }

    const qint64 nTableOffset = nHeaderOffset + getImageVxdHeader_rsrctab();
    if (!checkOffsetSize(nTableOffset, (qint64)nCount * nRecordSize)) {
        return listResult;
    }

    const QList<XLE_DEF::o32_obj> listObjects = getObjects();
    // Map through the page table: only legal (uncompressed) pages have a linear address -> offset relation
    QList<LE_PAGE_RECORD> listPages = getPageLayout();
    qint64 nPageSize = getImageVxdHeader_pagesize();
    QHash<quint64, qint32> mapPageIndex;  // (object << 32 | object page) -> first index in listPages

    for (qint32 i = 0; i < listPages.count(); i++) {
        quint64 nKey = ((quint64)listPages.at(i).nObject << 32) | listPages.at(i).nObjectPage;

        if (!mapPageIndex.contains(nKey)) {
            mapPageIndex.insert(nKey, i);
        }
    }

    listResult.reserve((qint32)nCount);

    for (quint32 i = 0; i < nCount; ++i) {
        const qint64 nOffset = nTableOffset + (qint64)i * nRecordSize;
        const quint16 nType = read_uint16(nOffset);
        const quint16 nName = read_uint16(nOffset + 2);
        const quint32 nSize = read_uint32(nOffset + 4);
        const quint16 nObject = read_uint16(nOffset + 8);
        const quint32 nObjectOffset = read_uint32(nOffset + 10);

        if ((nObject == 0) || (nObject > listObjects.count())) {
            continue;
        }

        XRESOURCE_STRUCT record = {};
        record.nSize = nSize;
        record.nAddress = (XADDR)listObjects.at(nObject - 1).o32_base + nObjectOffset;
        record.nOffset = -1;

        // The same result as objectOffsetToFileOffset(), with an index instead of a list scan per record
        if (nPageSize > 0) {
            quint64 nKey = ((quint64)nObject << 32) | (quint32)(nObjectOffset / nPageSize);
            qint32 nPageIndex = mapPageIndex.value(nKey, -1);

            if (nPageIndex != -1) {
                const LE_PAGE_RECORD &page = listPages.at(nPageIndex);
                qint64 nDelta = nObjectOffset % nPageSize;

                if ((page.pageType == LE_PAGE_TYPE_LEGAL) && page.bIsFileBacked && (nDelta < page.nFileSize)) {
                    record.nOffset = page.nFileOffset + nDelta;
                }
            }
        }

        record.nType = nType;
        record.nID = nName;
        record.sName = QString("Resource_%1").arg(nName);
        listResult.append(record);
    }

    return listResult;
}

XBinary::_MEMORY_MAP XLE::getMemoryMap(MAPMODE mapMode, PDSTRUCT *pPdStruct)
{
    Q_UNUSED(mapMode)

    // Build memory map from file parts (header/objects-as-segments/overlay)
    return _getMemoryMap(FILEPART_HEADER | FILEPART_SEGMENT | FILEPART_OVERLAY, pPdStruct);
}

qint64 XLE::getImageSize()
{
    // Compute image size as highest end VA among objects
    QList<XLE_DEF::o32_obj> objs = getObjects();
    XADDR maxEnd = 0;
    for (int i = 0; i < objs.size(); ++i) {
        // Approximate object size as sum of its pages
        XADDR base = objs.at(i).o32_base;
        quint32 pages = objs.at(i).o32_mapsize;
        quint32 pageSize = getImageVxdHeader_pagesize();
        XADDR end = base;

        if ((pages > 0) && (pageSize > 0)) {
            XADDR maxSpan = ((XADDR)LLONG_MAX - base) / pageSize;
            if (pages > maxSpan) {
                end = (XADDR)LLONG_MAX;
            } else {
                end = base + (XADDR)pages * (XADDR)pageSize;
            }
        }

        if (end > maxEnd) maxEnd = end;
    }
    return (qint64)maxEnd;
}

XADDR XLE::_getEntryPointAddress()
{
    // Entry point is base of start object + EIP
    quint32 startObj = getImageVxdHeader_startobj();
    quint32 eip = getImageVxdHeader_eip();
    if (startObj == 0) return (XADDR)-1;
    QList<XLE_DEF::o32_obj> objs = getObjects();
    if (startObj > (quint32)objs.size()) return (XADDR)-1;
    return (XADDR)objs.at(startObj - 1).o32_base + (XADDR)eip;
}

XBinary::MODE XLE::getMode()
{
    if (!isValid()) {
        return MODE_UNKNOWN;
    }

    qint64 nImageHeaderOffset = getImageVxdHeaderOffset();
    quint16 signature = read_uint16(nImageHeaderOffset);

    if (signature == XLE_DEF::S_IMAGE_VXD_SIGNATURE) {
        return MODE_16SEG;
        // return MODE_32;
    } else if (signature == XLE_DEF::S_IMAGE_LX_SIGNATURE) {
        return MODE_32;
    }

    return MODE_UNKNOWN;
}

QString XLE::getArch()
{
    return getImageLECpusS().value(getImageVxdHeader_cpu(), tr("Unknown"));
}

XBinary::ENDIAN XLE::getEndian()
{
    return ENDIAN_LITTLE;
}

XBinary::FT XLE::getFileType()
{
    FT result = FT_LE;

    if (isLE()) {
        result = FT_LE;
    } else if (isLX()) {
        result = FT_LX;
    }

    return result;
}

qint32 XLE::getType()
{
    return TYPE_EXE;  // TODO
}

QString XLE::getOsVersion()
{
    QString sResult = "";

    quint16 nOS = getImageVxdHeader_os();

    if (nOS == 3) {
        sResult = "4.X";
    } else if (nOS == 4) {
        sResult = "386";
    }

    return sResult;
}

XBinary::OSNAME XLE::getOsName()
{
    OSNAME result = OSNAME_UNKNOWN;

    quint16 nOS = getImageVxdHeader_os();

    if (nOS == 1) {
        result = OSNAME_OS2;
    } else if (nOS == 2) {
        result = OSNAME_WINDOWS;
    } else if (nOS == 3) {
        result = OSNAME_MSDOS;
    } else if (nOS == 4) {
        result = OSNAME_WINDOWS;
    }

    return result;
}

QString XLE::typeIdToString(qint32 nType)
{
    QString sResult = tr("Unknown");

    switch (nType) {
        case TYPE_UNKNOWN: sResult = tr("Unknown"); break;
        case TYPE_EXE: sResult = QString("EXE"); break;
    }

    return sResult;
}

QList<XBinary::MAPMODE> XLE::getMapModesList()
{
    QList<MAPMODE> listResult;

    listResult.append(MAPMODE_OBJECTS);
    listResult.append(MAPMODE_MAPS);

    return listResult;
}

qint64 XLE::getModuleAddress()
{
    return 0;  // TODO Check
}

QMap<quint64, QString> XLE::getImageLEMagics()
{
    QMap<quint64, QString> mapResult;

    mapResult.insert(0x454C, "IMAGE_VXD_SIGNATURE");
    mapResult.insert(0x584C, "IMAGE_LX_SIGNATURE");

    return mapResult;
}

QMap<quint64, QString> XLE::getImageLEMagicsS()
{
    QMap<quint64, QString> mapResult;

    mapResult.insert(0x454C, "VXD_SIGNATURE");
    mapResult.insert(0x584C, "LX_SIGNATURE");

    return mapResult;
}

QMap<quint64, QString> XLE::getImageLECpusS()
{
    QMap<quint64, QString> mapResult;

    mapResult.insert(0x01, "80286");
    mapResult.insert(0x02, "80386");
    mapResult.insert(0x03, "80486");
    mapResult.insert(0x04, "80586");
    mapResult.insert(0x20, "i860");
    mapResult.insert(0x21, "N11");
    mapResult.insert(0x40, "R2000");
    mapResult.insert(0x41, "R6000");
    mapResult.insert(0x42, "R4000");

    return mapResult;
}

QMap<quint64, QString> XLE::getImageLEOssS()
{
    QMap<quint64, QString> mapResult;

    mapResult.insert(0x00, "Unknown (any new-format OS)");
    mapResult.insert(0x01, "OS/2 (default)");
    mapResult.insert(0x02, "Windows");
    mapResult.insert(0x03, "DOS 4.x");
    mapResult.insert(0x04, "Windows 386");

    return mapResult;
}

QMap<quint64, QString> XLE::getImageLEMflagsS()
{
    QMap<quint64, QString> mapResult;

    // TODO

    return mapResult;
}

QString XLE::getFileFormatExtsString()
{
    return "LE(vxd lx)";
}

// --- Data headers/inspection and file parts ---------------------------------

QString XLE::structIDToString(quint32 nID)
{
    // Reuse DOS struct IDs for base if requested, else provide simple mapping for LE header
    switch (nID) {
        case XMSDOS::STRUCTID_IMAGE_DOS_HEADER: return QString("IMAGE_DOS_HEADER");
        case XMSDOS::STRUCTID_IMAGE_DOS_HEADEREX: return QString("IMAGE_DOS_HEADEREX");
        default: break;
    }
    // For LE/LX, expose a generic header id string
    return QString("IMAGE_VXD_HEADER");
}

QString XLE::structIDToFtString(quint32 nID)
{
    return structIDToString(nID).toUpper().remove(" ").remove("-");
}

quint32 XLE::ftStringToStructID(const QString &sFtString)
{
    QString sNormalized = sFtString.toUpper().remove(" ").remove("-");

    if (sNormalized == "IMAGE_DOS_HEADER") {
        return XMSDOS::STRUCTID_IMAGE_DOS_HEADER;
    }

    if (sNormalized == "IMAGE_DOS_HEADEREX") {
        return XMSDOS::STRUCTID_IMAGE_DOS_HEADEREX;
    }

    if (sNormalized == "IMAGE_VXD_HEADER") {
        return 1;
    }

    return 0;
}

// QList<XBinary::DATA_HEADER> XLE::getDataHeaders(const DATA_HEADERS_OPTIONS &dataHeadersOptions, PDSTRUCT *pPdStruct)
// {
//     QList<DATA_HEADER> listResult;

//     if (dataHeadersOptions.nID == XBinary::STRUCTID_UNKNOWN) {
//         // Root: defaults + DOS header + LE/LX header
//         DATA_HEADERS_OPTIONS opts = dataHeadersOptions;
//         opts.bChildren = true;
//         opts.dsID_parent = _addDefaultHeaders(&listResult, pPdStruct);
//         opts.dhMode = XBinary::DHMODE_HEADER;
//         opts.fileType = dataHeadersOptions.pMemoryMap->fileType;

//         // DOS header (extended)
//         {
//             DATA_HEADERS_OPTIONS dos = opts;
//             dos.nID = XMSDOS::STRUCTID_IMAGE_DOS_HEADEREX;
//             dos.locType = LT_OFFSET;
//             dos.nLocation = 0;
//             listResult.append(XMSDOS::getDataHeaders(dos, pPdStruct));
//         }

//         // LE/LX header at e_lfanew
//         qint64 nHdrOff = getImageVxdHeaderOffset();
//         if (nHdrOff != -1) {
//             DATA_HEADERS_OPTIONS le = opts;
//             le.nID = 1;  // local id placeholder
//             le.locType = LT_OFFSET;
//             le.nLocation = nHdrOff;

//             DATA_HEADER dh = _initDataHeader(le, QString("%1").arg(isLE() ? "IMAGE_VXD_HEADER(LE)" : "IMAGE_VXD_HEADER(LX)"));
//             dh.nSize = getImageVxdHeaderSize();
//             // Minimal key fields
//             dh.listRecords.append(
//                 getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_magic), 2, "e32_magic", VT_WORD, DRF_UNKNOWN, dataHeadersOptions.pMemoryMap->endian));
//             dh.listRecords.append(getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_cpu), 2, "e32_cpu", VT_WORD, DRF_UNKNOWN,
//             dataHeadersOptions.pMemoryMap->endian)); dh.listRecords.append(getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_os), 2, "e32_os", VT_WORD,
//             DRF_UNKNOWN, dataHeadersOptions.pMemoryMap->endian)); dh.listRecords.append(
//                 getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objtab), 4, "e32_objtab", VT_DWORD, DRF_OFFSET, dataHeadersOptions.pMemoryMap->endian));
//             dh.listRecords.append(
//                 getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objcnt), 4, "e32_objcnt", VT_DWORD, DRF_COUNT, dataHeadersOptions.pMemoryMap->endian));
//             dh.listRecords.append(
//                 getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_objmap), 4, "e32_objmap", VT_DWORD, DRF_OFFSET, dataHeadersOptions.pMemoryMap->endian));
//             dh.listRecords.append(
//                 getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_mpages), 4, "e32_mpages", VT_DWORD, DRF_COUNT, dataHeadersOptions.pMemoryMap->endian));
//             dh.listRecords.append(
//                 getDataRecord(offsetof(XLE_DEF::IMAGE_VXD_HEADER, e32_pagesize), 4, "e32_pagesize", VT_DWORD, DRF_SIZE, dataHeadersOptions.pMemoryMap->endian));
//             listResult.append(dh);
//         }
//     } else {
//         // For any DOS header request, delegate to base
//         if ((dataHeadersOptions.nID == XMSDOS::STRUCTID_IMAGE_DOS_HEADER) || (dataHeadersOptions.nID == XMSDOS::STRUCTID_IMAGE_DOS_HEADEREX)) {
//             listResult.append(XMSDOS::getDataHeaders(dataHeadersOptions, pPdStruct));
//         }
//     }

//     return listResult;
// }

QList<XBinary::FPART> XLE::getFileParts(quint32 nFileParts, qint32 nLimit, PDSTRUCT *pPdStruct)
{
    Q_UNUSED(pPdStruct)

    QList<FPART> listResult;

    if ((nLimit < -1) || (nLimit == 0)) {
        return listResult;
    }

    qint64 nTotal = getSize();
    qint64 nMaxOffset = 0;

    // Header
    if (nFileParts & FILEPART_HEADER) {
        FPART rec = {};
        rec.filePart = FILEPART_HEADER;
        rec.nFileOffset = 0;
        qint64 nImageHeaderOffset = getImageVxdHeaderOffset();
        qint64 nImageHeaderSizeValue = getImageVxdHeaderSize();
        qint64 nImageHeaderSize = 0;

        if (nImageHeaderOffset >= 0) {
            nImageHeaderSize = (nImageHeaderOffset <= (nTotal - nImageHeaderSizeValue)) ? (nImageHeaderOffset + nImageHeaderSizeValue) : nTotal;
        }

        rec.nFileSize = nImageHeaderSize;
        rec.nVirtualAddress = 0;
        rec.sName = tr("Header");
        if (nImageHeaderSize > 0) {
            listResult.append(rec);
            if ((nLimit != -1) && (listResult.count() >= nLimit)) return listResult;
        }

        nMaxOffset = qMax(nMaxOffset, rec.nFileOffset + rec.nFileSize);
    }

    // Segments/objects (treat as segments for file parts)
    // One part per run of legal pages that are stored linearly (consecutive pages, consecutive file data, full pages
    // except the last of the run), so that address <-> offset holds inside every part. Iterated, compressed and
    // zero-filled pages are not linear: their addresses stay virtual. The last run of an object covers the rest of
    // the object (o32_size) virtually.
    if (nFileParts & FILEPART_SEGMENT) {
        QList<XLE_DEF::o32_obj> objs = getObjects();
        QList<LE_PAGE_RECORD> listPages = getPageLayout(pPdStruct);
        qint64 nPageSize = getImageVxdHeader_pagesize();
        qint32 nPageIndex = 0;

        for (qint32 i = 0; i < objs.size(); i++) {
            QList<FPART> listRuns;
            FPART run = {};
            bool bRunOpen = false;
            bool bRunExtendable = false;
            quint32 nRunLastPage = 0;

            while ((nPageIndex < listPages.count()) && (listPages.at(nPageIndex).nObject < (quint32)(i + 1))) {
                nPageIndex++;
            }

            while ((nPageIndex < listPages.count()) && (listPages.at(nPageIndex).nObject == (quint32)(i + 1))) {
                const LE_PAGE_RECORD &page = listPages.at(nPageIndex);
                nPageIndex++;

                if (!page.bIsFileBacked) {
                    bRunExtendable = false;
                    continue;
                }

                nMaxOffset = qMax(nMaxOffset, page.nFileOffset + page.nFileSize);

                if (page.pageType != LE_PAGE_TYPE_LEGAL) {
                    bRunExtendable = false;
                    continue;
                }

                if (bRunOpen && bRunExtendable && (page.nObjectPage == nRunLastPage + 1) && (page.nFileOffset == run.nFileOffset + run.nFileSize)) {
                    run.nFileSize += page.nFileSize;
                } else {
                    if (bRunOpen) {
                        listRuns.append(run);
                    }

                    run = FPART();
                    run.filePart = FILEPART_SEGMENT;
                    run.nFileOffset = page.nFileOffset;
                    run.nFileSize = page.nFileSize;
                    run.nVirtualAddress = page.nAddress;
                    run.sName = QString("%1(%2)").arg(tr("Object")).arg(i + 1);
                    bRunOpen = true;
                }

                nRunLastPage = page.nObjectPage;
                bRunExtendable = (page.nFileSize >= nPageSize);
            }

            if (bRunOpen) {
                listRuns.append(run);
            }

            XADDR nObjectBase = (XADDR)objs.at(i).o32_base;
            XADDR nObjectEnd = nObjectBase + (XADDR)objs.at(i).o32_size;
            XADDR nCoveredStart = listRuns.isEmpty() ? nObjectEnd : listRuns.first().nVirtualAddress;

            if (nCoveredStart > nObjectBase) {
                // No linear file data at the start of the object (zero-filled, iterated or compressed pages, or bss):
                // the addresses exist, but only virtually
                FPART rec = {};
                rec.filePart = FILEPART_SEGMENT;
                rec.nFileOffset = -1;
                rec.nFileSize = 0;
                rec.nVirtualAddress = nObjectBase;
                rec.nVirtualSize = (qint64)(nCoveredStart - nObjectBase);
                rec.sName = QString("%1(%2)").arg(tr("Object")).arg(i + 1);
                listResult.append(rec);
                if ((nLimit != -1) && (listResult.count() >= nLimit)) return listResult;
            }

            for (qint32 j = 0; j < listRuns.count(); j++) {
                FPART rec = listRuns.at(j);
                XADDR nVirtualEnd = (j + 1 < listRuns.count()) ? listRuns.at(j + 1).nVirtualAddress : nObjectEnd;

                rec.nVirtualSize = rec.nFileSize;

                if ((nVirtualEnd > rec.nVirtualAddress) && ((qint64)(nVirtualEnd - rec.nVirtualAddress) > rec.nFileSize)) {
                    rec.nVirtualSize = (qint64)(nVirtualEnd - rec.nVirtualAddress);
                }

                listResult.append(rec);
                if ((nLimit != -1) && (listResult.count() >= nLimit)) return listResult;
            }
        }
    }

    if (nFileParts & FILEPART_OVERLAY) {
        if (nMaxOffset < nTotal) {
            FPART rec = {};
            rec.filePart = FILEPART_OVERLAY;
            rec.nFileOffset = nMaxOffset;
            rec.nFileSize = nTotal - nMaxOffset;
            rec.nVirtualAddress = (XADDR)-1;
            rec.sName = tr("Overlay");
            listResult.append(rec);
            if ((nLimit != -1) && (listResult.count() >= nLimit)) return listResult;
        }
    }

    return listResult;
}

QList<QString> XLE::getSearchSignatures()
{
    QList<QString> listResult;

    listResult.append("'MZ'");

    return listResult;
}

XBinary *XLE::createInstance(QIODevice *pDevice, bool bIsImage, XADDR nModuleAddress)
{
    Q_UNUSED(bIsImage)
    Q_UNUSED(nModuleAddress)

    return new XLE(pDevice);
}

bool XLE::handleInternalInfo(PDSTRUCT *pPdStruct)
{
    bool bResult = true;

    if (!isInternalInfoHandled()) {
        bResult = XMSDOS::handleInternalInfo(pPdStruct);
        if (!bResult) return false;

        XMSDOS::INTERNAL_INFO *pInfo = static_cast<XMSDOS::INTERNAL_INFO *>(XMSDOS::getInternalInfo(pPdStruct));
        if (!pInfo) return false;

        static_cast<XMSDOS::INTERNAL_INFO &>(m_internalInfo) = *pInfo;
        setIsInternalInfoHandled(true);
    }

    return bResult;
}

void *XLE::getInternalInfo(PDSTRUCT *pPdStruct)
{
    const bool bHandled = handleInternalInfo(pPdStruct);
    if (!bHandled) return nullptr;

    return &m_internalInfo;
}

void XLE::setInternalInfo(void *pInternalInfo)
{
    if (pInternalInfo) {
        m_internalInfo = *static_cast<INTERNAL_INFO *>(pInternalInfo);
        XMSDOS::setInternalInfo(static_cast<XMSDOS::INTERNAL_INFO *>(&m_internalInfo));
        setIsInternalInfoHandled(true);
    } else {
        m_internalInfo = INTERNAL_INFO();
        XMSDOS::setInternalInfo(nullptr);
        setIsInternalInfoHandled(false);
    }
}
