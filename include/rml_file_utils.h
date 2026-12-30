#ifndef RML_FILE_UTILS_H
#define RML_FILE_UTILS_H

#include <QVector>
#include <QString>
#include <QStringList>

#include <rbl_version.h>

namespace RFileUtils
{

    //! Remove file.
    void remove ( const QString &fileName );

    //! Rename file.
    void rename ( const QString &srcFileName,
                         const QString &dstFileName );

    //! List directory content.
    //! Directory path must contain directory separator at the end.
    unsigned int listDirectory ( const QString    &directory,
                                        QVector<QString> &directories,
                                        QVector<QString> &files);

    //! Return file extension.
    QString getExtension ( const QString &fileName );

    //! Return file name without an extension.
    QString removeExtension ( const QString &fileName );

    //! Build path.
    QString buildPath ( const QString &dirName, const QString &fileName );

    //! Create file name containing time step, e.g. model-00000012.rbm.
    //! Time step which the file name already contains is replaced.
    QString getFileNameWithTimeStep ( const QString &fileName,
                                      unsigned int   timeStepNumber );

    //! Create file name without time step.
    //! Time step is a number with 8 digits starting with two zeroes, so that dates (model-20260101.rbm)
    //! are not mistaken for it, or with 5 digits, as written by older versions.
    QString getFileNameWithOutTimeStep ( const QString &fileName );

    //! Find all existing files of given time step, including the ones with 5 digits written by older versions.
    //! File with the current naming is the first one.
    QStringList findFilesWithTimeStep ( const QString &fileName,
                                        unsigned int   timeStepNumber );

    //! Find existing file of given time step. If there is none, file name with the current naming is returned.
    QString findFileNameWithTimeStep ( const QString &fileName,
                                       unsigned int   timeStepNumber );

    //! Create file name containing suffix (basename-suffix.extension).
    QString getFileNameWithSuffix ( const QString &fileName,
                                           const QString &suffix );

    //! Return file suffix.
    QString getSuffix ( const QString &fileName );

    //! Check if file exists.
    bool fileExists ( const QString &fileName );

    //! Find last file
    QString findLastFile ( const QString &filePattern );

    //! Find files
    QStringList findFiles ( const QString &filePattern );

    //! Write link file.
    void writeLink(const QString &linkFileName, const QString &targetFileName, const RVersion &version, bool binary = true);

    //! Find link target file name.
    QString findLinkTargetFileName(const QString &linkFileName, const QString &targetFileName);

};

#endif /* RML_FILE_UTILS_H */
