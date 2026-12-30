#include <QDir>
#include <QFileInfo>

#include <rbl_error.h>
#include <rbl_logger.h>

#include "rml_file_utils.h"
#include "rml_file_io.h"

namespace RFileUtils
{

    void remove(const QString &fileName)
    {
        if (!QFile::remove(fileName))
        {
            throw RError(RError::Type::RemoveFile,R_ERROR_REF,"Failed to remove the file \'" + fileName + "\'");
        }
    }

    void rename(const QString &srcFileName, const QString &dstFileName)
    {
        if (!QFile::rename(srcFileName,dstFileName))
        {
            throw RError(RError::Type::RemoveFile,R_ERROR_REF,"Failed to rename the file \'" + srcFileName + "\' to \'" + dstFileName + "\'");
        }
    }

    unsigned int listDirectory(const QString &directory,
                                             QVector<QString> &directories,
                                             QVector<QString> &files)
    {
        QDir dir(directory);

        QStringList dirList = dir.entryList(QDir::Dirs);
        QStringList fileList = dir.entryList(QDir::Files);

        directories = dirList.toVector();
        files = fileList.toVector();

        return directories.size() + files.size();
    }

    //! Return position of the dot in front of the extension, or size of the file name if there is none.
    static qsizetype findExtension(const QString &fileName)
    {
        // Compressed file has two extensions.
        static const QString compressedExtension(".json.gz");

        if (fileName.endsWith(compressedExtension,Qt::CaseInsensitive))
        {
            return fileName.size() - compressedExtension.size();
        }
        const qsizetype dotPos = fileName.lastIndexOf('.');
        return dotPos < 0 ? fileName.size() : dotPos;
    }

    QString getExtension(const QString &fileName)
    {
        const QString name = QFileInfo(fileName).fileName();
        return name.mid(findExtension(name) + 1);
    }

    QString removeExtension(const QString &fileName)
    {
        QFileInfo fi(fileName);
        return buildPath(fi.path(),fi.baseName());
    }

    QString buildPath(const QString &dirName, const QString &fileName)
    {
        QDir dir(dirName);
        return dir.filePath(fileName);
    }

    //! Number of digits of the time step number in file names.
    static const int timeStepWidth = 8;

    //! Number of digits used by older versions.
    static const int oldTimeStepWidth = 5;

    //! Remove time step from the file name and return position at which it belongs.
    static qsizetype removeTimeStep(QString &fileName)
    {
        const qsizetype dashPos = fileName.lastIndexOf('-');
        const qsizetype dotPos = findExtension(fileName);

        if (dashPos < 0 || dashPos > dotPos)
        {
            return dotPos;
        }

        const QString number = fileName.mid(dashPos+1,dotPos-dashPos-1);

        for (const QChar &digit : number)
        {
            if (!digit.isDigit())
            {
                return dotPos;
            }
        }
        // Two leading zeroes tell time steps from dates.
        if ((number.size() == timeStepWidth && number.startsWith("00")) || number.size() == oldTimeStepWidth)
        {
            fileName.remove(dashPos,dotPos-dashPos);
            return dashPos;
        }
        return dotPos;
    }

    //! Create file name containing time step with given number of digits.
    static QString buildFileNameWithTimeStep(const QString &fileName, unsigned int timeStepNumber, int width)
    {
        if (fileName.isEmpty())
        {
            return QString();
        }

        QString fileNameWithTs(fileName);
        const qsizetype position = removeTimeStep(fileNameWithTs);

        return fileNameWithTs.insert(position,QString("-%1").arg(timeStepNumber,width,10,QChar('0')));
    }

    QString getFileNameWithTimeStep(const QString &fileName, unsigned int timeStepNumber)
    {
        return buildFileNameWithTimeStep(fileName,timeStepNumber,timeStepWidth);
    }

    QString getFileNameWithOutTimeStep(const QString &fileName)
    {
        QString fileNameWithoutTs(fileName);
        removeTimeStep(fileNameWithoutTs);
        return fileNameWithoutTs;
    }

    QStringList findFilesWithTimeStep(const QString &fileName, unsigned int timeStepNumber)
    {
        QStringList fileNames;
        for (int width : {timeStepWidth, oldTimeStepWidth})
        {
            const QString fileNameWithTs = buildFileNameWithTimeStep(fileName,timeStepNumber,width);
            if (!fileNameWithTs.isEmpty() && fileExists(fileNameWithTs) && !fileNames.contains(fileNameWithTs))
            {
                fileNames.append(fileNameWithTs);
            }
        }
        return fileNames;
    }

    QString findFileNameWithTimeStep(const QString &fileName, unsigned int timeStepNumber)
    {
        const QStringList fileNames = findFilesWithTimeStep(fileName,timeStepNumber);
        return fileNames.isEmpty() ? getFileNameWithTimeStep(fileName,timeStepNumber) : fileNames.first();
    }

    QString getFileNameWithSuffix(const QString &fileName, const QString &suffix)
    {
        return removeExtension(fileName) + "-" + suffix + "." + getExtension(fileName);
    }

    QString getSuffix(const QString &fileName)
    {
        if (fileName.isEmpty())
        {
            return QString();
        }

        int dashPos = fileName.lastIndexOf("-");
        int dotPos = fileName.lastIndexOf(".");

        if (dotPos < 0)
        {
            dotPos = fileName.size();
        }

        if (dashPos < 0)
        {
            return QString();
        }

        if (dashPos != dotPos && dotPos > dashPos)
        {
            QString suffix(fileName);

            suffix.remove(dotPos,suffix.length() - dotPos);
            suffix.remove(0,dashPos);

            return suffix;
        }
        else
        {
            return QString();
        }
    }

    bool fileExists(const QString &fileName)
    {
        return QFile::exists(fileName);
    }

    QString findLastFile(const QString &filePattern)
    {
        QFileInfo fileInfo(filePattern);

        QStringList nameFilters;
        nameFilters << fileInfo.fileName();

        QDir dir(fileInfo.absolutePath());

        QStringList fileList = dir.entryList(nameFilters,QDir::Files,QDir::Reversed);

        if (fileList.count() > 0)
        {
            return dir.filePath(fileList.at(0));
        }
        return QString();
    }

    QStringList findFiles(const QString &filePattern)
    {
        QFileInfo fileInfo(filePattern);

        QStringList nameFilters;
        nameFilters << fileInfo.fileName();

        QDir dir(fileInfo.absolutePath());

        QStringList fileList = dir.entryList(nameFilters,QDir::Files,QDir::Reversed);

        QStringList fileNames;
        for (int i=0; i<fileList.count();i++)
        {
            fileNames.append(dir.filePath(fileList.at(i)));
        }
        return fileNames;
    }

    void writeLink(const QString &linkFileName, const QString &targetFileName, const RVersion &version, bool binary)
    {
        if (linkFileName.isEmpty() || targetFileName.isEmpty())
        {
            throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
        }

    //    QString ext = RFileManager::getExtension(linkFileName);
        // Find relative path.
        QDir linkFileDir(QFileInfo(linkFileName).absoluteDir());
        QString relativeTargetFileName(linkFileDir.relativeFilePath(targetFileName));

        if (binary)
        {
            RLogger::info("Writing binary link file \'%s\'\n",linkFileName.toUtf8().constData());
            RLogger::debug("Version: \'%s\'\n",version.toString().toUtf8().constData());
            RLogger::debug("Target: \'%s\'\n",relativeTargetFileName.toUtf8().constData());

            RSaveFile linkFile(linkFileName,RSaveFile::BINARY);

            if (!linkFile.open(QIODevice::WriteOnly))
            {
                throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",linkFileName.toUtf8().constData());
            }
            RFileIO::writeBinary(linkFile,RFileHeader(R_FILE_TYPE_LINK,version,relativeTargetFileName));

            linkFile.commit();
        }
        else
        {
            RLogger::info("Writing ascii link file \'%s\'\n",linkFileName.toUtf8().constData());
            RLogger::debug("Version: \'%s\'\n",version.toString().toUtf8().constData());
            RLogger::debug("Target: \'%s\'\n",relativeTargetFileName.toUtf8().constData());

            RSaveFile linkFile(linkFileName,RSaveFile::ASCII);

            if (!linkFile.open(QIODevice::WriteOnly | QIODevice::Text))
            {
                throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",linkFileName.toUtf8().constData());
            }

            RFileIO::writeAscii(linkFile,RFileHeader(R_FILE_TYPE_LINK,version,"\"" + relativeTargetFileName + "\""));

            linkFile.commit();
        }
    }

    QString findLinkTargetFileName(const QString &linkFileName, const QString &targetFileName)
    {
        QString processedTargetFileName(targetFileName);
        if (QFileInfo(processedTargetFileName).isRelative())
        {
            processedTargetFileName = QDir::cleanPath(buildPath(QFileInfo(linkFileName).absoluteDir().absolutePath(),processedTargetFileName));
        }

        return processedTargetFileName;
    }
}
