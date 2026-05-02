#include "LimitDialog.h"

#include <QFormLayout>
#include <QIntValidator>
#include <QDoubleValidator>
#include <QSettings>
#include <QMessageBox>
#include <QCoreApplication>

using namespace std;

LimitDialog::LimitDialog(QWidget *parent) : QDialog(parent)
{
	auto relativePriceValidator = new QDoubleValidator();
	relativePriceValidator->setRange(0.0, 1.0, 2);
	_relativePriceLimitEdit = new QLineEdit();
	_relativePriceLimitEdit->setValidator(relativePriceValidator);
	
	auto absolutePriceValidator = new QIntValidator();
	absolutePriceValidator->setRange(0, 1000);
	_absolutePriceLimitEdit = new QLineEdit();
	_absolutePriceLimitEdit->setValidator(absolutePriceValidator);

	auto positionValidator = new QIntValidator();
	positionValidator->setRange(0, 10000000);
	_positionLimitEdit = new QLineEdit();
	_positionLimitEdit->setValidator(positionValidator);

	auto orderValidator = new QIntValidator();
	orderValidator->setRange(0, 10000000);
	_volumeLimitEdit = new QLineEdit();
	_volumeLimitEdit->setValidator(orderValidator);

	_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);

	auto layout = new QFormLayout();
	layout->addRow("Relative Price Deviation:", _relativePriceLimitEdit);
	layout->addRow("Absolute Price Deviation:", _absolutePriceLimitEdit);
	layout->addRow("Position limit:", _positionLimitEdit);
	layout->addRow("Volume limit:", _volumeLimitEdit);
	layout->addRow(_buttonBox);

	setLayout(layout);
	setWindowTitle("Limit");
	adjustSize();

	setupMQSession();

	QObject::connect(_buttonBox, SIGNAL(accepted()), this, SLOT(onAccepted()));
	QObject::connect(_buttonBox, SIGNAL(rejected()), this, SLOT(reject()));
}

void LimitDialog::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::RISK_CONTROL_SETTING).toStdString()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool LimitDialog::initialize()
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::RISK_CONTROL_SETTING);
	message->setByteProperty("Type", QUERY_RISK_CONTROL_PARAMETERS);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	auto listener = tmpConsumer->getMessageListener();
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	QMessageBox messageBox;
	messageBox.setText("Initializing Risk Controller Parameters...");
	messageBox.setWindowTitle("Initializing");
	messageBox.setStandardButtons(QMessageBox::Cancel);
	messageBox.show();
	auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	{
		if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
			tmpConsumer->close();
	};
	connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);
	bool isLast = false;
	try
	{
		while (true)
		{
			unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast) break;
				auto scope = message->getString("scope");
				if (scope != "global") continue;
				_relativePriceLimit = message->getDouble("relativePriceLimit");
				_absolutePriceLimit = message->getInt("absolutePriceLimit");
				_positionLimit = message->getInt("positionLimit");
				_volumeLimit = message->getInt("volumeLimit");

				_relativePriceLimitEdit->setText(QString::number(_relativePriceLimit, 'f', 2));
				_absolutePriceLimitEdit->setText(QString::number(_absolutePriceLimit));
				_positionLimitEdit->setText(QString::number(_positionLimit));
				_volumeLimitEdit->setText(QString::number(_volumeLimit));

				_consumer->setMessageListener(this);
				return true;
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
	return false;
}

void LimitDialog::onAccepted()
{
	_relativePriceLimit = _relativePriceLimitEdit->text().toDouble();
	_absolutePriceLimit = _absolutePriceLimitEdit->text().toInt();
	_positionLimit = _positionLimitEdit->text().toInt();
	_volumeLimit = _volumeLimitEdit->text().toInt();

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (int)MessageGroup::RISK_CONTROL_SETTING);
	message->setByteProperty("Type", UPDATE_RISK_CONTROL_PARAMETERS);
	message->setDouble("relativePriceLimit", _relativePriceLimit);
	message->setInt("absolutePriceLimit", _absolutePriceLimit);
	message->setInt("positionLimit", _positionLimit);
	message->setInt("volumeLimit", _volumeLimit); 
	message->setString("scope", "global");
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());

	accept();
}

void LimitDialog::setParameter(cms::MapMessage const* message_)
{
	if (!message_)
	{
		return;
	}
	string scope = message_->getString("scope");
	if (scope != "global") return;
	_relativePriceLimit = message_->getDouble("relativePriceLimit");
	_absolutePriceLimit = message_->getInt("absolutePriceLimit");
	_positionLimit = message_->getInt("positionLimit");
	_volumeLimit = message_->getInt("volumeLimit");

	_relativePriceLimitEdit->setText(QString::number(_relativePriceLimit, 'f', 2));
	_absolutePriceLimitEdit->setText(QString::number(_absolutePriceLimit));
	_positionLimitEdit->setText(QString::number(_positionLimit));
	_volumeLimitEdit->setText(QString::number(_volumeLimit));
}

void LimitDialog::onMessage(Message const* message_)
{
	const MapMessage* mapMessage = dynamic_cast<const MapMessage*> (message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case PUBLISH_RISK_CONTROL_PARAMETERS:
		setParameter(mapMessage);
		break;
	default:
		break;
	}
}