#pragma once

#include "MessageService.h"

#include <QDialog>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QAbstractButton>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/TextMessage.h>
#include <cms/BytesMessage.h>
#include <cms/MapMessage.h>
#include <cms/ExceptionListener.h>
#include <cms/MessageListener.h>

class LimitDialog : public QDialog, public cms::MessageListener
{
	Q_OBJECT

public:
	static LimitDialog & getInstance()
	{
		static LimitDialog instance;
		return instance;
	}
	virtual ~LimitDialog() {};

	bool initialize();
	void setParameter(cms::MapMessage const* message_);

private:
	LimitDialog(QWidget *parent = Q_NULLPTR);
	LimitDialog(LimitDialog & other_) = delete;
	LimitDialog(LimitDialog const& other_) = delete;
	LimitDialog& operator=(LimitDialog const& rhs) = delete;

	QDialogButtonBox *_buttonBox = Q_NULLPTR;
	QLineEdit *_relativePriceLimitEdit = Q_NULLPTR;
	QLineEdit *_absolutePriceLimitEdit = Q_NULLPTR;
	QLineEdit *_positionLimitEdit = Q_NULLPTR;
	QLineEdit *_volumeLimitEdit = Q_NULLPTR;
	double _relativePriceLimit;
	int _absolutePriceLimit;
	int _positionLimit, _volumeLimit;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;
	
	void setupMQSession();
	void onMessage(Message const* message_);

private slots:
	void onAccepted();
};