#pragma once
#include <QObject>
#include <QSound>
#include <QTimer>

#include <atomic>

class SoundService : public QObject
{
	Q_OBJECT

public:
	static SoundService & getInstance()
	{
		static SoundService instance;
		return instance;
	}
	virtual ~SoundService() = default;

	bool start();
	int getSoundSet();
	bool setSound(int modeSet_);

public slots:
	void onBeat();
	void onBeated();
	void onQuery();
	void onWarning();
	void onStrategyAutoClose();

private:
	SoundService(QObject *parent = Q_NULLPTR);
	SoundService(SoundService const& other_) = delete;
	SoundService(SoundService& other_) = delete;
	SoundService& operator=(SoundService const& rhs_) = delete;

	bool _beatFlag = false;
	bool _beatedFlag = false;
	bool _queryFlag = false;
	bool _warningFlag = false;
	bool _autoStrategyStopFlag = false;
	
	bool _beatSetFlag = false;
	bool _beatedSetFlag = false;
	bool _querySetFlag = false;
	bool _warningSetFlag = false;
	bool _autoStopWarningSetFlag = false;
	bool _runningFlag = false;

	QTimer* _soundTimer;
	void doSound();

	QMetaObject::Connection _beatConnection;
	QMetaObject::Connection _beatedConnection;
	QMetaObject::Connection _queryConnection;
	QMetaObject::Connection _warningConnection;
	QMetaObject::Connection _autoStopWarningConnection;
};