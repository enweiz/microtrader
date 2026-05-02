#pragma once
#include <sstream>
#include <vector>
#include <iterator>
#include <map>

#include <QString>
#include <QVector>
#include <QDate>
#include <QStringList>
#include <sstream>
#include <cassert>
#include <type_traits>

template<typename ElementType, typename Out>
void split(const std::string &s, char delim, Out result)
{
	std::stringstream ss;
	ss.str(s);
	std::string item;
	while (std::getline(ss, item, delim))
	{
		*(result++) = item;
	}
}

std::vector<std::string> split(const std::string &s, char delim);
QVector<QString> split(const QString &s, char delim);

std::map<QString, QString>  parseMessage(const std::vector<std::string> &tokens_);
std::map<QString, QString>  parseMessage(const QStringList &tokens_, char keyValueSeperator_ = '=');

template<typename T>
typename std::enable_if<std::is_enum<T>::value, void>::type splitBytes(std::vector<unsigned char> const& source_, std::vector<T> & target_)
{
	auto sizeT = sizeof(T);
	assert(source_.size() % sizeT == 0);
	int nTs = source_.size() / sizeT;
	for (int i = 0; i < nTs; ++i)
	{
		std::underlying_type<T>::type value;
		memset(&value, 0, sizeof std::underlying_type<T>::type);
		for (int j = 0; j < sizeT; ++j)
			value |= source_[i * sizeT + j] << 8 * (sizeT - 1 - j);
		target_.push_back(static_cast<T>(value));
	}
}

template<typename T>
typename std::enable_if<!std::is_enum<T>::value, void>::type splitBytes(std::vector<unsigned char> const& source_, std::vector<T> & target_)
{
	auto sizeT = sizeof(T);
	assert(source_.size() % sizeT == 0);
	int nTs = source_.size() / sizeT;
	for (int i = 0; i < nTs; ++i)
	{
		T value;
		memset(&value, 0, sizeof T);
		for (int j = 0; j < sizeT; ++j)
			value |= source_[i * sizeT + j] << 8 * (sizeT - 1 - j);
		target_.push_back(value);
	}
}

QString GetProgramDir();
extern QString GetMonth[12][4];
inline QDate longToDate(int64_t date)
{
	return QDate(1970, 1, 1).addDays(date);
}

inline int64_t dateToLong(QDate date)
{
	return QDate(1970, 1, 1).daysTo(date);
}

QString getRepeatString(char character_, int num_);
QString getFixLengthString(const QString& rawString_, int length_, Qt::AlignmentFlag alignFlag_);
void outputClientMMLog();