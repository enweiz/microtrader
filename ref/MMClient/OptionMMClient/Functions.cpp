#include "functions.h"
#include "DataTypes.h"
#include "ObligationStaterModel.h"
#include "RiskSourceModel.h"
#include "TradeDataModel.h"
#include "OrderDataModel.h"
#include "StrategyDataModel.h"

#include <Windows.h>
#include <map>
#include <QDir>
#include <QFile>

using namespace std;

std::vector<std::string> split(const std::string &s, char delim)
{
	std::vector<std::string> elems;
	split<std::string>(s, delim, std::back_inserter(elems));
	return elems;
}

QVector<QString> split(const QString &s, char delim)
{
	return s.split(delim, QString::SplitBehavior::SkipEmptyParts).toVector();
}

map<QString, QString>  parseMessage(const vector<string> &tokens_)
{
	try
	{
		map<QString, QString> ret;
		for (auto &token : tokens_)
		{
			auto splitPos = token.find_first_of(LEVEL_3_DELIMINATOR);
			auto key = QString::fromStdString(token.substr(0, splitPos));
			QString value;
			if (key == "instrumentname")
				value = QString::fromLocal8Bit(token.substr(splitPos + 1).data());
			else
			    value = token.substr(splitPos + 1).data();
			ret[key] = value;
		}
		return ret;
	}
	catch (exception &e)
	{
		//print log;
	}
	return map<QString, QString>();
}

map<QString, QString>  parseMessage(const QStringList &tokens_, char keyValueSeperator_)
{
	try
	{
		map<QString, QString> ret;
		for (auto &token : tokens_)
		{
			auto subTokens = token.split(keyValueSeperator_);
			ret[subTokens[0]] = subTokens[1];
		}
		return ret;
	}
	catch (exception &e)
	{
		//print log;
	}
	return map<QString, QString>();
}

QString GetProgramDir()
{
	return QDir::currentPath() + "/";
}

QString GetMonth[12][4] = 
{ 
	{"Jan", "255", "250", "250"},
	{"Feb", "240", "255", "240" },
	{"Mar", "100", "149", "237" },
	{"Apr", "152", "251", "152" },
	{"May", "255", "250", "250" },
	{"Jun", "218", "112", "214" },
	{"Jul", "131", "111", "255" },
	{"Aug", "30", "144", "255" },
	{"Sep", "0", "255", "127" },
	{"Oct", "255", "193", "193" },
	{"Nov", "255", "165", "79" },
	{"Dec", "171", "130", "255" }
};

QString getRepeatString(char character_, int num_)
{
	QString ret = "";
	for (int i = 0; i < num_; ++i)
	{
		ret += character_;
	}
	return ret;
}

QString getFixLengthString(const QString& rawString_, int length_, Qt::AlignmentFlag alignFlag_)
{
	QString ret = "";
	auto rawLen = rawString_.toLocal8Bit().length();
	if (rawLen < length_)
	{
		if (alignFlag_ == Qt::AlignmentFlag::AlignRight)
		{
			for (int i = 0; i < length_ - rawLen; ++i)
			{
				ret += " ";
			}
			ret += rawString_;
		}
		else if (alignFlag_ == Qt::AlignmentFlag::AlignCenter)
		{
			int afterLen = (length_ - rawLen) / 2;
			int beforeLen = length_ - rawLen - afterLen;
			for (int i = 0; i < beforeLen; ++i)
			{
				ret += " ";
			}
			ret += rawString_;
			for (int i = 0; i < afterLen; ++i)
			{
				ret += " ";
			}
		}
		else//if (alignFlag_ == Qt::AlignmentFlag::AlignLeft)
		{
			ret += rawString_;
			for (int i = 0; i < length_ - rawLen; ++i)
			{
				ret += " ";
			}
		}
	}
	else
	{
		ret = rawString_;
	}

	return ret;
}

void outputClientMMLog()
{
	QDir dir;
	QString logDir = dir.currentPath() + "/ClientLog";
	if (!dir.exists(logDir))
	{
		dir.mkpath(logDir);
	}

	QString fileDir = logDir + "/ClientLog_" + QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".log";
	QFile file(fileDir);
	file.open(QIODevice::WriteOnly | QIODevice::Text);

	QString title = "OptionMMClient自动生成日志\n生成时间：" + QDateTime::currentDateTime().toString("yyyy年MM月dd日 hh:mm:ss") + "\n";
	file.write(title.toUtf8());
	file.write(ObligationStaterModel::getInstance().getLog().toUtf8());
	file.write(RiskSourceModel::getInstance().getLog().toUtf8());
	file.write(TradeDataModel::getInstance().getLog().toUtf8());
	file.write(OrderDataModel::getInstance().getLog().toUtf8());
	file.write(StrategyDataModel::getInstance().getLog().toUtf8());

	file.close();
}