#include "SoundService.h"
#include "TradeDataModel.h"
#include "QuoteRequestDataModel.h"
#include "AbnormalNoticeDataModel.h"
#include "AutoTimingStop.h"

#include <QSettings>

SoundService::SoundService(QObject *parent) : QObject(parent)
{
	_soundTimer = new QTimer(this);
	_soundTimer->setInterval(250);
	
	connect(_soundTimer, &QTimer::timeout, this, &SoundService::doSound);
}

bool SoundService::start()
{
	QSettings systemModes(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto soundSet = systemModes.value("GlobalSetting/SoundMode").toInt();
	return setSound(soundSet);
}

void SoundService::doSound()
{
	if (_beatFlag)
	{
		QSound::play(":/Sounds/Sounds/Firearms/02guncock2.wav");
		_beatFlag = false;
	}

	if (_beatedFlag)
	{
		QSound::play(":/Sounds/Sounds/Weapons/01whip.wav");
		_beatedFlag = false;
	}

	if (_queryFlag)
	{
		QSound::play(":/Sounds/Sounds/Firearms/03colt45.wav");
		_queryFlag = false;
	}

	if (_warningFlag)
	{
		QSound::play(":/Sounds/Sounds/BellsSirens/07bushorn.wav");
		_warningFlag = false;
	}

	if (_autoStrategyStopFlag)
	{
		QSound::play(":/Sounds/Sounds/BellsSirens/01smallbell.wav");
		_autoStrategyStopFlag = false;
	}
}

void SoundService::onBeat()
{
	_beatFlag = true;
}

void SoundService::onBeated()
{
	_beatedFlag = true;
}

void SoundService::onQuery()
{
	_queryFlag = true;
}

void SoundService::onWarning()
{
	_warningFlag = true;
}

void SoundService::onStrategyAutoClose()
{
	_autoStrategyStopFlag = true;
}

bool SoundService::setSound(int modeSet_)
{
	int beatFlag = 1;
	int beatedFlag = 1 << 1;
	int queryFlag = 1 << 2;
	int warningFlag = 1 << 3;
	int autoStopWarningFlag = 1 << 4;
	if (!modeSet_)
	{
		if (_runningFlag)
		{
			disconnect(_beatConnection);
			disconnect(_beatedConnection);
			disconnect(_queryConnection);
			disconnect(_warningConnection);
			disconnect(_autoStopWarningConnection);

			_beatSetFlag = false;
			_beatedSetFlag = false;
			_querySetFlag = false;
			_warningSetFlag = false;
			_autoStopWarningSetFlag = false;

			_soundTimer->stop();
			_runningFlag = false;
		}
	}
	else
	{
		if (modeSet_&beatFlag)
		{
			_beatConnection = connect(&TradeDataModel::getInstance(), &TradeDataModel::tradeBeat, this, &SoundService::onBeat);
			_beatSetFlag = true;
		}
		else
		{
			disconnect(_beatConnection);
			_beatSetFlag = false;
		}
		if (modeSet_&beatedFlag)
		{
			_beatedConnection = connect(&TradeDataModel::getInstance(), &TradeDataModel::tradeBeated, this, &SoundService::onBeated);
			_beatedSetFlag = true;
		}
		else
		{
			disconnect(_beatedConnection);
			_beatedSetFlag = false;
		}
		if (modeSet_&queryFlag)
		{
			_queryConnection = connect(&QuoteRequestDataModel::getInstance(), &QuoteRequestDataModel::gotQuoteRequest, this, &SoundService::onQuery);
			_querySetFlag = true;
		}
		else
		{
			disconnect(_queryConnection);
			_querySetFlag = false;
		}
		if (modeSet_&warningFlag)
		{
			_warningConnection = connect(&AbnormalNoticeDataModel::getInstance(), &AbnormalNoticeDataModel::warning, this, &SoundService::onWarning);
			_warningSetFlag = true;
		}
		else
		{
			disconnect(_warningConnection);
			_warningSetFlag = false;
		}
		if (modeSet_&autoStopWarningFlag)
		{
			_autoStopWarningConnection = connect(&AutoTimingService::getInstance(), &AutoTimingService::autoStop, this, &SoundService::onStrategyAutoClose);
			_autoStopWarningSetFlag = true;
		}
		else
		{
			disconnect(_autoStopWarningConnection);
			_autoStopWarningSetFlag = false;
		}

		if (!_runningFlag)
		{
			_soundTimer->start();
			_runningFlag = true;
		}
	}

	QSettings systemModes(CONFIG_FILE_PATH, QSettings::IniFormat);
	systemModes.setValue("GlobalSetting/SoundMode", getSoundSet());

	return true;
}

int SoundService::getSoundSet()
{
	int soundSet = 0;
	soundSet |= int(_beatSetFlag);
	soundSet |= int(_beatedSetFlag) << 1;
	soundSet |= int(_querySetFlag) << 2;
	soundSet |= int(_warningSetFlag) << 3;
	soundSet |= int(_autoStopWarningSetFlag) << 4;
	return soundSet;
}