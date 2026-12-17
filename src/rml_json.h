#ifndef RML_JSON_H
#define RML_JSON_H

#include <cmath>
#include <limits>
#include <vector>

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include <rbl_r3vector.h>

//! Helper functions shared by fromJson() and toJson() methods.
//! Read functions return false and leave the value untouched if the key is missing
//! or its value has a different type, so that defaults are kept.
class RJson
{

    public:

        //! Convert double to Json value.
        //! Json has no representation of non-finite numbers, so they are stored as strings.
        static QJsonValue fromDouble(double value)
        {
            if (std::isfinite(value))
            {
                return QJsonValue(value);
            }
            if (std::isnan(value))
            {
                return QJsonValue(QString("nan"));
            }
            return QJsonValue(QString(value > 0.0 ? "inf" : "-inf"));
        }

        //! Convert Json value to double.
        static bool toDouble(const QJsonValue &json, double &value)
        {
            if (json.isDouble())
            {
                value = json.toDouble();
                return true;
            }
            if (json.isString())
            {
                const QString text = json.toString();
                if (text == "nan")
                {
                    value = std::numeric_limits<double>::quiet_NaN();
                    return true;
                }
                if (text == "inf" || text == "-inf")
                {
                    value = std::numeric_limits<double>::infinity();
                    if (text == "-inf")
                    {
                        value = -value;
                    }
                    return true;
                }
            }
            return false;
        }

        //! Convert Json value to unsigned integer.
        static bool toUInt(const QJsonValue &json, uint &value)
        {
            const qint64 number = json.toInteger(-1);
            if (number < 0 || number > qint64(std::numeric_limits<uint>::max()))
            {
                return false;
            }
            value = uint(number);
            return true;
        }

        //! Convert vector of unsigned integers to Json array.
        static QJsonArray fromVector(const std::vector<uint> &values)
        {
            QJsonArray jArray;
            for (uint value : values)
            {
                jArray.append(qint64(value));
            }
            return jArray;
        }

        //! Convert vector of doubles to Json array.
        static QJsonArray fromVector(const std::vector<double> &values)
        {
            QJsonArray jArray;
            for (double value : values)
            {
                jArray.append(RJson::fromDouble(value));
            }
            return jArray;
        }

        //! Convert vector of objects to Json array.
        template <typename T>
        static QJsonArray fromObjects(const std::vector<T> &objects)
        {
            QJsonArray jArray;
            for (const T &object : objects)
            {
                jArray.append(object.toJson());
            }
            return jArray;
        }

        //! Convert Json array to vector of unsigned integers.
        static bool toVector(const QJsonValue &json, std::vector<uint> &values)
        {
            if (!json.isArray())
            {
                return false;
            }
            const QJsonArray jArray = json.toArray();
            std::vector<uint> newValues(std::size_t(jArray.size()));
            for (qsizetype i=0; i<jArray.size(); i++)
            {
                if (!RJson::toUInt(jArray.at(i),newValues[std::size_t(i)]))
                {
                    return false;
                }
            }
            values.swap(newValues);
            return true;
        }

        //! Convert Json array to vector of doubles.
        static bool toVector(const QJsonValue &json, std::vector<double> &values)
        {
            if (!json.isArray())
            {
                return false;
            }
            const QJsonArray jArray = json.toArray();
            std::vector<double> newValues(std::size_t(jArray.size()));
            for (qsizetype i=0; i<jArray.size(); i++)
            {
                if (!RJson::toDouble(jArray.at(i),newValues[std::size_t(i)]))
                {
                    return false;
                }
            }
            values.swap(newValues);
            return true;
        }

        static bool read(const QJsonObject &json, const char *key, bool &value)
        {
            const QJsonValue v = json[QLatin1StringView(key)];
            if (!v.isBool())
            {
                return false;
            }
            value = v.toBool();
            return true;
        }

        static bool read(const QJsonObject &json, const char *key, int &value)
        {
            const QJsonValue v = json[QLatin1StringView(key)];
            // Two different defaults tell a missing or non-integer value.
            if (v.toInt(0) != v.toInt(1))
            {
                return false;
            }
            value = v.toInt();
            return true;
        }

        static bool read(const QJsonObject &json, const char *key, uint &value)
        {
            return RJson::toUInt(json[QLatin1StringView(key)],value);
        }

        static bool read(const QJsonObject &json, const char *key, double &value)
        {
            return RJson::toDouble(json[QLatin1StringView(key)],value);
        }

        static bool read(const QJsonObject &json, const char *key, QString &value)
        {
            const QJsonValue v = json[QLatin1StringView(key)];
            if (!v.isString())
            {
                return false;
            }
            value = v.toString();
            return true;
        }

        static bool read(const QJsonObject &json, const char *key, std::vector<uint> &values)
        {
            return RJson::toVector(json[QLatin1StringView(key)],values);
        }

        static bool read(const QJsonObject &json, const char *key, std::vector<double> &values)
        {
            return RJson::toVector(json[QLatin1StringView(key)],values);
        }

        static bool read(const QJsonObject &json, const char *key, RR3Vector &value)
        {
            std::vector<double> values;
            if (!RJson::read(json,key,values) || values.size() != 3)
            {
                return false;
            }
            value = RR3Vector(values[0],values[1],values[2]);
            return true;
        }

        //! Read object which has fromJson() method.
        template <typename T>
        static bool readObject(const QJsonObject &json, const char *key, T &object)
        {
            const QJsonValue v = json[QLatin1StringView(key)];
            if (!v.isObject())
            {
                return false;
            }
            object = T::fromJson(v.toObject());
            return true;
        }

        //! Read array of objects which have fromJson() method.
        template <typename T>
        static bool readObjects(const QJsonObject &json, const char *key, std::vector<T> &objects)
        {
            const QJsonValue v = json[QLatin1StringView(key)];
            if (!v.isArray())
            {
                return false;
            }
            const QJsonArray jArray = v.toArray();
            objects.clear();
            objects.reserve(std::size_t(jArray.size()));
            for (qsizetype i=0; i<jArray.size(); i++)
            {
                objects.push_back(T::fromJson(jArray.at(i).toObject()));
            }
            return true;
        }

};

#endif /* RML_JSON_H */
