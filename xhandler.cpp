/* Copyright (c) 2026-2026 hors<horsicq@gmail.com>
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
#include "xhandler.h"

XHandler::XHandler(QObject *pParent) : QObject(pParent)
{
}

void XHandler::addRecord_Remove(QList<RECORD> *pListRecords, const QString &sFilename)
{
    RECORD record = {};
    record.xhandler = XHANDLER_REMOVE;
    record.mapOptions.insert(RECORD_OPTION_FILENAME_SOURCE, sFilename);
    pListRecords->append(record);
}

void XHandler::addRecord_Copy(QList<RECORD> *pListRecords, const QString &sFilenameSource, const QString &sFilenameDest)
{
    RECORD record = {};
    record.xhandler = XHANDLER_COPY;
    record.mapOptions.insert(RECORD_OPTION_FILENAME_SOURCE, sFilenameSource);
    record.mapOptions.insert(RECORD_OPTION_FILENAME_DEST, sFilenameDest);
    pListRecords->append(record);
}

void XHandler::addRecord_Move(QList<RECORD> *pListRecords, const QString &sFilenameSource, const QString &sFilenameDest)
{
    RECORD record = {};
    record.xhandler = XHANDLER_MOVE;
    record.mapOptions.insert(RECORD_OPTION_FILENAME_SOURCE, sFilenameSource);
    record.mapOptions.insert(RECORD_OPTION_FILENAME_DEST, sFilenameDest);
    pListRecords->append(record);
}

void XHandler::processRecords(QList<RECORD> *pListRecords, XBinary::PDSTRUCT *pDStruct)
{
    if (pListRecords) {
        runRecords(*pListRecords, pDStruct, Policy::Replace);
    }
}

void XHandler::processCollectionRecords(const QList<RECORD> &records, XBinary::PDSTRUCT *pDStruct)
{
    runRecords(records, pDStruct, Policy::Collection);
}

void XHandler::runRecords(const QList<RECORD> &records, XBinary::PDSTRUCT *pDStruct, Policy policy)
{
    if (records.isEmpty()) return;

    const bool bCollection = policy == Policy::Collection;
    if (bCollection) {
        // Only a copy batch for a single source can end in a removal.
        const QString source = records.first().mapOptions.value(RECORD_OPTION_FILENAME_SOURCE).toString();
        for (int i = 0; i < records.size(); ++i) {
            const RECORD &record = records.at(i);
            const bool validAction = record.xhandler == XHANDLER_COPY ||
                                     (record.xhandler == XHANDLER_MOVE && records.size() == 1) ||
                                     (record.xhandler == XHANDLER_REMOVE && i > 0 && i == records.size() - 1);
            if (!validAction || source.isEmpty() || record.mapOptions.value(RECORD_OPTION_FILENAME_SOURCE).toString() != source) {
                emit errorMessage(tr("Invalid collection transfer list"));
                return;
            }
        }
    }

    XBinary::PDSTRUCT pdStructEmpty = XBinary::createPdStruct();
    if (!pDStruct) {
        pDStruct = &pdStructEmpty;
    }
    const XBinary::PDSTRUCTLIFETIME progressLifetime = XBinary::retainPdStructLifetime(pDStruct);
    if (!progressLifetime.isValid()) return;

    qint32 _nFreeIndex = XBinary::reservePdStructRecord(pDStruct, records.size());

    QSet<QString> copied;
    bool bTransferFailed = false;
    for (const RECORD &record : records) {
        if (!XBinary::isPdStructNotCanceled(pDStruct)) {
            break;
        }

        const QString sSource = QDir::cleanPath(record.mapOptions.value(RECORD_OPTION_FILENAME_SOURCE).toString());
        const QString sDest = QDir::cleanPath(record.mapOptions.value(RECORD_OPTION_FILENAME_DEST).toString());

        if (record.xhandler == XHANDLER_REMOVE) {
            if (bCollection && (bTransferFailed || copied.isEmpty())) {
                break;
            }
            if (!QFile::remove(sSource)) {
                emit errorMessage(QString("%1: %2").arg(tr("Cannot remove file"), sSource));
            }
        } else if (record.xhandler == XHANDLER_COPY || record.xhandler == XHANDLER_MOVE) {
            // Different detections of the same input can expand to the same output path.
            if (!bCollection || !copied.contains(sDest)) {
                const bool bMove = record.xhandler == XHANDLER_MOVE;
                if (!bCollection && QFile::exists(sDest)) {
                    QFile::remove(sDest);
                }

                // QFile refuses to replace an existing destination. Check links
                // as well, including dangling links and aliases of the source.
                const bool bOccupied = bCollection && (QFile::exists(sDest) || QFileInfo(sDest).isSymLink());
                const bool bSuccess = !bOccupied && (bMove ? QFile::rename(sSource, sDest) : QFile::copy(sSource, sDest));
                if (!bSuccess) {
                    bTransferFailed = true;
                    const QString reason = bMove ? tr("Cannot move file") : tr("Cannot copy file");
                    const QString path = bCollection ? sSource + " -> " + sDest : sSource;
                    emit errorMessage(QString("%1: %2").arg(reason, path));
                } else if (bCollection && !bMove) {
                    copied.insert(sDest);
                }
            }
        }

        if (!XBinary::setPdStructCurrentIncrementChecked(pDStruct, _nFreeIndex, progressLifetime)) {
            return;
        }
    }

    if (XBinary::isPdStructLifetimeAlive(progressLifetime)) {
        XBinary::setPdStructFinished(pDStruct, _nFreeIndex);
    }
}
