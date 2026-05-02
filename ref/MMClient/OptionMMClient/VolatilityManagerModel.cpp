#include "VolatilityManagerModel.h"
#include "WingModelCurve.h"
#include "LocalLinearModelCurve.h"
#include "CombineCurve.h"
#include "MarketImpliedCurve.h"
#include "WeightedAverageCurve.h"
#include "EnhancedWingCurveVC.h"
#include "EnhancedWingCurveVCSC.h"
#include "RestrainedMarketImpliedCurve.h"
#include "Functions.h"
#include "VolatilityManagerPlusMiniManager.h"

#include <QMessageBox>
#include <QSettings>
#include <QCoreApplication>
#include <QAbstractButton>

#include <cassert>
using namespace std;
using namespace cms;

VolatilityManagerModel::VolatilityManagerModel(QObject *parent):QObject(parent)
{
	setupMQSession();
	connect(this, &VolatilityManagerModel::dataGet, this, &VolatilityManagerModel::onDataGet, Qt::QueuedConnection);
}

void VolatilityManagerModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), QString("Group=%1").arg((int)MessageGroup::VOLATILITY_CURVE).toStdString()));
	_consumer->setMessageListener(this);
	//_consumer.reset(_session->createConsumer(_destinationS2C.get()));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::NON_PERSISTENT);
}

bool VolatilityManagerModel::initializeData()
{
	_data.clear();
	_dataMap.clear();

	unique_ptr<Session> session(MessageService::getInstance().createSession());
	unique_ptr<MapMessage> message(session->createMapMessage());
	message->setByteProperty("Group", static_cast<int>(MessageGroup::VOLATILITY_CURVE));
	message->setByteProperty("Type", QUERY_ALL_VOLATILITY_CURVES);
	unique_ptr<TemporaryQueue> tmpQueue(session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(session->createConsumer(tmpQueue.get()));
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	/*QMessageBox messageBox;
	messageBox.setText("Initializing Volatility Curves...");
	messageBox.setWindowTitle("Initializing");
	messageBox.setStandardButtons(QMessageBox::Cancel);
	messageBox.show();
	auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	{
		if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
			tmpConsumer->close();
	};
	connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);*/

	bool isLast = false;
	try
	{
		while (true)
		{
			auto message = shared_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast)
					break;
				onDataGet(message);
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		//QMessageBox::warning(0, "IllegalStateException", e.what(), QMessageBox::Ok);
		return false;
	}
	if (isLast)
	{
		_isDataInitialized = true;
		return true;
	}
	else
	{
		return false;
	}
}

void VolatilityManagerModel::onDataGet(shared_ptr<MapMessage> message_)
{
	if (!message_->itemExists("cvnm"))
	{
		QMessageBox::warning(0, "Key doesn't exist", "Key 'cvnm' not exists for curve.");
		return;
	}
	auto curveName = QString::fromStdString(message_->getString("cvnm"));
	if (!_data.contains(curveName))
	{ 
		onDataNew(message_);
	}
	else
	{
		onDataUpdate(message_);
	}
}

void VolatilityManagerModel::onDataNew(std::shared_ptr<cms::MapMessage> message_)
{
	try
	{
		auto curveName = QString::fromStdString(message_->getString("cvnm"));
		auto curveType = static_cast<CurveTypeId>(message_->getInt("ctid"));
		switch (curveType)
		{
		case CurveTypeId::Wing:
			_data.insert(curveName, make_shared<WingModelCurve>());
			break;
		case CurveTypeId::VcFittedWing:
			_data.insert(curveName, make_shared<WingModelCurve>());
			break;
		case CurveTypeId::EnhancedWingCurveVC:
			_data.insert(curveName, make_shared<EnhancedWingCurveVC>());
			break;
		case CurveTypeId::EnhancedWingCurveVCSC:
			_data.insert(curveName, make_shared<EnhancedWingCurveVCSC>());
			break;
		case CurveTypeId::LocalLinear:
			_data.insert(curveName, make_shared<LocalLinearModelCurve>());
			break;
		case CurveTypeId::CombineMA:
			_data.insert(curveName, make_shared<CombineCurve>());
			break;
		case CurveTypeId::MarketImplied:
			_data.insert(curveName, make_shared<MarketImpliedCurve>());
			break;
		case CurveTypeId::WeightedAverage:
			_data.insert(curveName, make_shared<WeightedAverageCurve>());
			break;
		case CurveTypeId::RestrainedMarketImplied:
			_data.insert(curveName, make_shared<RestrainedMarketImpliedCurve>());
			break;
		default:
			_data.insert(curveName, make_shared<VolatilityCurve>());
			break;
		}
		auto curve = _data[curveName];
		curve->curveName = curveName;
		curve->exchangeId = static_cast<ExchangeId>(message_->getInt("exid"));
		curve->underlyingId = QString::fromStdString(message_->getString("ulid"));
		curve->expiryDate = longToDate(message_->getLong("expd"));
		curve->curveTypeId = curveType;
		curve->isApplied = message_->getBoolean("iapl");
		curve->isAutoFitCurve = message_->getBoolean("iafc");
		curve->isAutoFitOffset = message_->getBoolean("iafo");
		curve->refitRequested = message_->getBoolean("rfrq");
		curve->isFutureReferenceFixed = message_->getBoolean("ifrf");
		curve->minSpot = message_->getDouble("misp");
		curve->maxSpot = message_->getDouble("masp");
		curve->minSigma = message_->getDouble("misg");
		curve->maxSigma = message_->getDouble("masg");
		curve->futureReference = message_->getDouble("fref");
		curve->setParameters(QString::fromStdString(message_->getString("prmt")));
		if (curve->isApplied)
			_dataMap[curve->exchangeId][curve->underlyingId][curve->expiryDate] = curve;
	}
	catch (exception const& e)
	{
		//QMessageBox::warning(0, "onDataNew", e.what());
		return;
	}
}

void VolatilityManagerModel::onDataUpdate(shared_ptr<MapMessage> message_)
{
	auto curveName = QString::fromStdString(message_->getString("cvnm"));
	auto curve = _data[curveName];
	for (auto const& key : message_->getMapNames())
	{
		if (key == "iapl")
		{
			bool isApplied = message_->getBoolean(key);
			if (!curve->isApplied && isApplied)
			{
				_dataMap[curve->exchangeId][curve->underlyingId][curve->expiryDate] = curve;
				emit currentAppliedCurveChanged(curve->exchangeId, curve->underlyingId, curve->expiryDate, curve);
			}
			curve->isApplied = isApplied;
		}
		else if (key == "iafc")
		{
			curve->isAutoFitCurve = message_->getBoolean(key);
			emit curve->autoFitCurveChanged(curve->isAutoFitCurve);
		}
		else if (key == "iafo")
		{
			curve->isAutoFitOffset = message_->getBoolean(key);
			emit curve->autoFitOffsetChanged(curve->isAutoFitOffset);
		}
		else if (key == "rfrq")
		{
			curve->refitRequested = message_->getBoolean(key);
			emit curve->refitRequestedChanged(curve->refitRequested);
		}
		else if (key == "ifrf")
		{
			curve->isFutureReferenceFixed = message_->getBoolean(key);
			emit curve->futureReferenceFixedChanged(curve->isFutureReferenceFixed);
		}
		else if (key == "misp")
		{
			curve->minSpot = message_->getDouble(key);
			emit curve->minSpotChanged(curve->minSpot);
		}
		else if (key == "masp")
		{
			curve->maxSpot = message_->getDouble(key);
			emit curve->maxSpotChanged(curve->maxSpot);
		}
		else if (key == "misg")
		{
			curve->minSigma = message_->getDouble(key);
			emit curve->minSigmaChanged(curve->minSigma);
		}
		else if (key == "masg")
		{
			curve->maxSigma = message_->getDouble(key);
			emit curve->maxSigmaChanged(curve->maxSigma);
		}
		else if (key == "fref")
		{
			curve->futureReference = message_->getDouble(key);
			emit curve->futureReferenceChanged(curve->futureReference);
		}
		else if (key == "prmt")
		{
			curve->setParameters(QString::fromStdString(message_->getString("prmt")));
		}
	}
}

void VolatilityManagerModel::onMessage(Message const* message_)
{
	shared_ptr<MapMessage> mapMessage = shared_ptr<MapMessage>(dynamic_cast<MapMessage*>(message_->clone()));
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	RespondResult result;
	switch (type)
	{
	case PUBLISH_CURVE:
		emit dataGet(mapMessage);
		break;
	default:
		break;
	}
}

std::shared_ptr<VolatilityCurve> VolatilityManagerModel::getCurrentCurve(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
{
	return _dataMap[exchangeId_][underlyingId_][expiryDate_];
}

QVector<std::shared_ptr<VolatilityCurve>> VolatilityManagerModel::getAllCurvesForExpiry(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
{
	QVector<std::shared_ptr<VolatilityCurve>> result;
	for (auto curve : _data)
	{
		if (curve->exchangeId == exchangeId_ && curve->underlyingId == underlyingId_ && curve->expiryDate == expiryDate_)
		{
			result.push_back(curve);
		}
	}
	return result;
}

void VolatilityManagerModel::addCurve(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QString curveName_, CurveTypeId curveTypeId_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::VOLATILITY_CURVE);
	message->setByteProperty("Type", (unsigned char)ADD_VOLATILITY_CURVE);
	message->setByte("exchangeId", (int)exchangeId_);
	message->setString("underlyingId", underlyingId_.toStdString());
	message->setByte("curveTypeId", (unsigned char)curveTypeId_);
	message->setLong("expiryDate", dateToLong(expiryDate_));
	message->setString("curveName", curveName_.toStdString());
	message->setDouble("minSigma", minSigma_);
	message->setDouble("maxSigma", maxSigma_);
	message->setDouble("minSpot", minSpot_);
	message->setDouble("maxSpot", maxSpot_);
	_producer->send(message.get());
}

void VolatilityManagerModel::setCurve(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QString curveName_)
{
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::VOLATILITY_CURVE);
	message->setByteProperty("Type", (unsigned char)APPLY_VOLATILITY_CURVE);
	message->setByte("exchangeId", (int)exchangeId_);
	message->setString("underlyinId", underlyingId_.toStdString());
	message->setLong("expiryDate", dateToLong(expiryDate_));
	message->setString("curveName", curveName_.toStdString());
	_producer->send(message.get());
}

void VolatilityManagerModel::onEdit(QString const& curveName_)
{
	auto &curve = _data[curveName_];
	if (!curve) return;
	shared_ptr<VolatilityCurve> cachedCurve;
	switch (curve->curveTypeId)
	{
	case CurveTypeId::Wing:
		cachedCurve = make_shared<WingModelCurve>();	
		break;
	case CurveTypeId::VcFittedWing:
		cachedCurve = make_shared<WingModelCurve>();
		break;
	case CurveTypeId::EnhancedWingCurveVC:
		cachedCurve = make_shared<EnhancedWingCurveVC>();
		break;
	case CurveTypeId::EnhancedWingCurveVCSC:
		cachedCurve = make_shared<EnhancedWingCurveVCSC>();
		break;
	case CurveTypeId::RestrainedMarketImplied:
		cachedCurve = make_shared<RestrainedMarketImpliedCurve>();
		break;
	case CurveTypeId::LocalLinear:
		cachedCurve = make_shared<LocalLinearModelCurve>();
		break;
	case CurveTypeId::CombineMA:
		cachedCurve = make_shared<CombineCurve>();
		break;
	case CurveTypeId::MarketImplied:
		cachedCurve = make_shared<MarketImpliedCurve>();
		break;
	case CurveTypeId::WeightedAverage:
		cachedCurve = make_shared<WeightedAverageCurve>();
		break;
	default:
		cachedCurve = make_shared<VolatilityCurve>();
		break;
	}
	cachedCurve->isApplied = curve->isApplied;
	cachedCurve->isAutoFitCurve = curve->isAutoFitCurve;
	cachedCurve->isAutoFitOffset = curve->isAutoFitOffset;
	cachedCurve->isFutureReferenceFixed = curve->isFutureReferenceFixed;
	cachedCurve->curveTypeId = curve->curveTypeId;
	cachedCurve->minSpot = curve->minSpot;
	cachedCurve->maxSpot = curve->maxSpot;
	cachedCurve->minSigma = curve->minSigma;
	cachedCurve->maxSigma = curve->maxSigma;
	cachedCurve->futureReference = curve->futureReference;
	cachedCurve->setParameters(curve->getParameters()); 
	cachedCurve->old_parameters = curve->old_parameters;
	cachedCurve->old_futureReference = curve->old_futureReference;
	curve.swap(cachedCurve);
	_editingCurves[curveName_] = cachedCurve; 
}

void VolatilityManagerModel::onSave(QString const& curveName_)
{
	auto curve = _editingCurves[curveName_];
	if (!curve) return;
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::VOLATILITY_CURVE);
	message->setByteProperty("Type", (unsigned char)UPDATE_VOLATILITY_CURVE);
	message->setString("curveName", curveName_.toStdString());
	message->setBoolean("isAutoFitCurve", curve->isAutoFitCurve);
	message->setBoolean("isAutoFitOffset", curve->isAutoFitOffset);
	message->setBoolean("isFutureReferenceFixed", curve->isFutureReferenceFixed);
	message->setByte("curveTypeId", (unsigned char)curve->curveTypeId);
	message->setDouble("minSpot", curve->minSpot);
	message->setDouble("maxSpot", curve->maxSpot);
	message->setDouble("minSigma", curve->minSigma);
	message->setDouble("maxSigma", curve->maxSigma);
	message->setDouble("futureReference", curve->futureReference);
	message->setString("parameters", curve->getParameters().toStdString());
	_producer->send(message.get());
	_editingCurves[curveName_].swap(_data[curveName_]);
	_editingCurves.remove(curveName_);
}

void VolatilityManagerModel::onRevert(QString const& curveName_)
{
	auto &_cachedCurve = _data[curveName_];
	auto &_actualCurve = _editingCurves[curveName_];
	if (!_actualCurve || !_cachedCurve) return;
	_actualCurve->isApplied = _cachedCurve->isApplied;
	_actualCurve->isAutoFitCurve = _cachedCurve->isAutoFitCurve;
	_actualCurve->isAutoFitOffset = _cachedCurve->isAutoFitOffset;
	_actualCurve->isFutureReferenceFixed = _cachedCurve->isFutureReferenceFixed;
	_actualCurve->curveTypeId = _cachedCurve->curveTypeId;
	_actualCurve->minSpot = _cachedCurve->minSpot;
	_actualCurve->maxSpot = _cachedCurve->maxSpot;
	_actualCurve->minSigma = _cachedCurve->minSigma;
	_actualCurve->maxSigma = _cachedCurve->maxSigma;
	_actualCurve->futureReference = _cachedCurve->futureReference;
	_actualCurve->setParameters(_cachedCurve->getParameters());

	_editingCurves[curveName_].swap(_data[curveName_]);
	emit _actualCurve->autoFitCurveChanged(_actualCurve->isAutoFitCurve);
	emit _actualCurve->autoFitOffsetChanged(_actualCurve->isAutoFitOffset);
	emit _actualCurve->futureReferenceFixedChanged(_actualCurve->isFutureReferenceFixed);
	emit _actualCurve->minSpotChanged(_actualCurve->minSpot);
	emit _actualCurve->maxSpotChanged(_actualCurve->maxSpot);
	emit _actualCurve->minSigmaChanged(_actualCurve->minSigma);
	emit _actualCurve->maxSigmaChanged(_actualCurve->maxSigma);
	emit _actualCurve->futureReferenceChanged(_actualCurve->futureReference);
	_editingCurves.remove(curveName_);
}

void VolatilityManagerModel::onRequestRefit(QString const& curveName_)
{
	auto curve = _data[curveName_];
	assert(curve != nullptr);
	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::VOLATILITY_CURVE);
	message->setByteProperty("Type", (unsigned char)UPDATE_VOLATILITY_CURVE);
	message->setString("curveName", curveName_.toStdString());
	message->setBoolean("refitRequested", true);
	_producer->send(message.get());
}

std::pair<bool, bool> VolatilityManagerModel::getAppliedCurveFitCondition(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
{
	for (auto pCurve : _data)
	{
		if (pCurve->exchangeId == exchangeId_
			&& pCurve->underlyingId == underlyingId_
			&& pCurve->expiryDate == expiryDate_
			&& pCurve->isApplied)
		{
			return { pCurve->getFitCondition(), pCurve->isAutoFitCurve };
		}
	}
	return { false, false };
}

void VolatilityManagerModel::autoForceRefit(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
{
	auto volitilityManager = VolatilityManagerPlusMiniManager::getInstance().getVolatilityManagerPlusMini(exchangeId_, underlyingId_);
	if (volitilityManager->autoForceRefit(expiryDate_))
	{
		volitilityManager->show();
		volitilityManager->activateWindow();
	}
}

// do backup [9/16/2020 liujl5]
void VolatilityManagerModel::onBackUp() {
	QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
	settings.beginWriteArray("VolatilityManagerModel/Parameters", _data.size());
	int i = 0;
	for (QMap<QString, std::shared_ptr<VolatilityCurve>>::iterator it= _data.begin();
		it!= _data.end();++it,++i)
	{
		std::shared_ptr<VolatilityCurve> _curve = it.value();
		if (_curve != Q_NULLPTR)
		{ 
			settings.setArrayIndex(i);
			settings.setValue("curveName", it.key());
			settings.setValue("curveTypeId", (int)_curve->curveTypeId);

			double old_futureReference=0;
			QString old_parameters;
			if (_editingCurves.contains(it.key())) {
				old_futureReference = _editingCurves[it.key()]->futureReference;
				old_parameters = _editingCurves[it.key()]->getParameters();
			}
			else {
				old_futureReference = _curve->futureReference;
				old_parameters = _curve->getParameters(); 
			} 
			settings.setValue("parameters", old_parameters);
			settings.setValue("fref", old_futureReference);
			_curve->setParametersBackUp(old_parameters);
			_curve->old_futureReference = old_futureReference;

			if (_editingCurves.contains(it.key()))
			{
				std::shared_ptr<VolatilityCurve> _editcurve = _editingCurves[it.key()];
				_editcurve->old_futureReference = old_futureReference;
				_editcurve->setParametersBackUp(old_parameters);
			}
		}
	}
	settings.endArray(); 
	 
}
void VolatilityManagerModel::onShowBackUp(bool checked) {
	if (checked)
	{
		QSettings settings(CONFIG_FILE_PATH, QSettings::IniFormat);
		int size = settings.beginReadArray("VolatilityManagerModel/Parameters");
		for (int i = 0; i < size; ++i)
		{
			settings.setArrayIndex(i);
			QString _curveName = settings.value("curveName").toString();
			if (_data.contains(_curveName))
			{
				int curveTypeId = settings.value("curveTypeId").toInt();
				std::shared_ptr<VolatilityCurve> _curve = _data[_curveName];
				if (_curve != Q_NULLPTR
					&& (int)_curve->curveTypeId == curveTypeId)
				{
					_curve->old_futureReference = settings.value("fref").toDouble();
					_curve->setParametersBackUp(settings.value("parameters").toString());
					if (_editingCurves.contains(_curveName))
					{
						std::shared_ptr<VolatilityCurve> _editcurve = _editingCurves[_curveName];
						_editcurve->old_futureReference = _curve->old_futureReference;
						_editcurve->setParametersBackUp(_curve->getParametersBackUp());
					}
				}
			}
		}
		settings.endArray(); 
	}
}
 