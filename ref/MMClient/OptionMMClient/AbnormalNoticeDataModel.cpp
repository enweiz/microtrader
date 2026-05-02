#include "AbnormalNoticeDataModel.h"
#include "AbnormalNoticeWindow.h"
#include "InstrumentDataModel.h"
#include "ObligationStaterModel.h"
#include "TradingPageFormMiniManager.h"
#include "VolatilityManagerModel.h"
#include "TradingTimeManager.h"

using namespace std;

const QMap<AbnormalNoticeColumnHeader, QString> AbnormalNoticeDataModel::headerText
{
	{AbnormalNoticeColumnHeader::ID, "Id"},
	{AbnormalNoticeColumnHeader::TYPE, "Type"},
	{AbnormalNoticeColumnHeader::SOURCE, "Source"},
	{AbnormalNoticeColumnHeader::STATUS, "Status"},
	{AbnormalNoticeColumnHeader::MESSAGE, "Message"},
	{AbnormalNoticeColumnHeader::LEVEL, "Level"},
	{AbnormalNoticeColumnHeader::INSTRUMENTID, "InstrumentID"},
	{AbnormalNoticeColumnHeader::NOTICETIMESTAMP, "NoticeTimestamp"},
	{AbnormalNoticeColumnHeader::RELIEVETIMESTAMP, "RelieveTimestamp"},
	{AbnormalNoticeColumnHeader::HANDLE_BUTTON, "Handle"},
};

AbnormalNoticeDataModel::AbnormalNoticeDataModel(QObject *parent) : QAbstractTableModel(parent)
{
};

void AbnormalNoticeDataModel::cleanupWindows()
{
	for (auto contractWindow : _contractWindows)
	{
		if (contractWindow)
		{
			contractWindow->close();
		}
	}
}

int AbnormalNoticeDataModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int AbnormalNoticeDataModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(AbnormalNoticeColumnHeader::Count);
}

QVariant AbnormalNoticeDataModel::data(const QModelIndex &index, int role) const
{
	auto column = static_cast<AbnormalNoticeColumnHeader>(index.column());
	auto rowData = _data[index.row()];
	if (role == Qt::DisplayRole)
	{
		switch (column)
		{
		case AbnormalNoticeColumnHeader::ID:
			return rowData.id;
		case AbnormalNoticeColumnHeader::TYPE:
			return ABNORMAL_NOTICE_TYPE_TEXT[rowData.type];
		case AbnormalNoticeColumnHeader::SOURCE:
			return CLIENT_INFORMATION_SOURCE_TEXT[rowData.source];
		case AbnormalNoticeColumnHeader::STATUS:
			return ABNORMAL_STATUS_TEXT[rowData.status];
		case AbnormalNoticeColumnHeader::LEVEL:
			return rowData.level;
		case AbnormalNoticeColumnHeader::MESSAGE:
			return rowData.message;
		case AbnormalNoticeColumnHeader::INSTRUMENTID:
			return rowData.instrumentId;
		case AbnormalNoticeColumnHeader::NOTICETIMESTAMP:
			return rowData.noticeTimestamp.toString("yyyy/MM/dd hh:mm:ss.zzz");
		case AbnormalNoticeColumnHeader::RELIEVETIMESTAMP:
			return rowData.relieveTimestamp.toString("yyyy/MM/dd hh:mm:ss.zzz");
		case AbnormalNoticeColumnHeader::HANDLE_BUTTON:
			if (rowData.status == AbnormalStatus::UNHANDLED)
			{
				return "handle";
			}
			else
			{
				return "handled";
			}
		default:
			break;
		}
	}
	else if (role == Qt::BackgroundRole)
	{
		switch (column)
		{
		case AbnormalNoticeColumnHeader::HANDLE_BUTTON:
			if (rowData.status == AbnormalStatus::UNHANDLED)
			{
				return QColor(Qt::gray);
			}
			break;
		default:
			break;
		}
		if (rowData.type == AbnormalNoticeType::RETRY_FULL)
		{
			auto retryfullColor = QColor(Qt::red);
			retryfullColor.setAlphaF(0.5);
			return retryfullColor;
		}
		else if (rowData.type == AbnormalNoticeType::TRADE_FULL)
		{
			auto tradefullColor = QColor(Qt::darkGreen);
			tradefullColor.setAlphaF(0.5);
			return tradefullColor;
		}
		else if (rowData.type == AbnormalNoticeType::PANIC_MODE)
		{
			return QColor(Qt::red);
		}
		else if (rowData.type == AbnormalNoticeType::VOLATILITY_CURVE_NOT_FIT)
		{
			auto volNotFitColor = QColor(Qt::blue);
			volNotFitColor.setAlphaF(0.5);
			return volNotFitColor;
		}
		else if (rowData.type == AbnormalNoticeType::NON_CONTINUOUS_QUOTE)
		{
			// 橙色
			return QColor(255 , 128 , 64);
		}
		else if (rowData.type == AbnormalNoticeType::TOTAL_ORDER_SENT_ALERT)
		{
			auto totalOrderSentNumColor = QColor(Qt::magenta);
			totalOrderSentNumColor.setAlphaF(0.5);
			return totalOrderSentNumColor;
		}
		else if (rowData.type == AbnormalNoticeType::TIMERATIO_ORDER_SENT_ALERT)
		{
			auto timeRatioOrderSentNumColor = QColor(Qt::darkMagenta);
			timeRatioOrderSentNumColor.setAlphaF(0.5);
			return timeRatioOrderSentNumColor;
		}
	}
	else if (role == Qt::TextColorRole)
	{
		switch (column)
		{
		case AbnormalNoticeColumnHeader::HANDLE_BUTTON:
			if (rowData.status == AbnormalStatus::UNHANDLED)
			{
				return QColor(Qt::red);
			}
			else
			{
				return QColor(Qt::gray);
			}
			break;
		default:
			break;
		}
	}
	else if (role == Qt::TextAlignmentRole)
	{
		switch (column)
		{
		case AbnormalNoticeColumnHeader::HANDLE_BUTTON:
			return Qt::AlignCenter;
		default:
			break;
		}
	}
	else if (role == Qt::FontRole)
	{
		switch (column)
		{
		case AbnormalNoticeColumnHeader::HANDLE_BUTTON:
		{
			QFont boldFont = QFont();
			boldFont.setBold(true);
			return boldFont;
		}
		break;
		default:
			return QFont();
		}
	}
	else if (role == Qt::UserRole)
	{
		auto rowData = _data[index.row()];
		return QVariant::fromValue(rowData);
	}
	return QVariant();
}

QVariant AbnormalNoticeDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<AbnormalNoticeColumnHeader>(section)];
	}
	return QVariant();
}

bool AbnormalNoticeDataModel::initializeData()
{
	auto& insModel = InstrumentDataModel::getInstance();
	for (auto ins : insModel.data())
	{
		initIns(ins->instrumentId);
	}
	for (auto expiryData : insModel.expiryData())
	{
		initTenure(expiryData->exchangeId, expiryData->underlyingId, expiryData->expiryDate);
		initUnderlying(expiryData->exchangeId, expiryData->underlyingId);
	}

	_timer = new QTimer();
	connect(_timer, SIGNAL(timeout()), this, SLOT(timeout()));
	_timer->start(1000);
	return true;
}

void AbnormalNoticeDataModel::initIns(QString instrumentId_)
{
	auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
	if (!pInstrument) return;
	auto& newData = _instrumentConditionMap[instrumentId_];
	newData.bidSideTraded = pInstrument->bidSideTraded;
	newData.askSideTraded = pInstrument->askSideTraded;
	newData.bidSideAllowed = pInstrument->bidSideAllowed;
	newData.askSideAllowed = pInstrument->askSideAllowed;
	newData.retries = pInstrument->retries;
	newData.maxRetries = pInstrument->maxRetries;

	bool abnormalFlag = false;
	for (int i = 0; i < MAX_LEVEL; ++i)
	{
		if (newData.bidSideTraded[i] >= newData.bidSideAllowed[i] && newData.bidSideTraded[i]
			&& (!_bidSideTradeFullMap.contains(instrumentId_) || _bidSideTradeFullMap[instrumentId_] == -1))
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TRADE_FULL;
			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "买方成交打满: limit=" + QString::number(newData.bidSideAllowed[i]) + ", traded=" + QString::number(newData.bidSideTraded[i]);
			newAbnormalData.instrumentId = instrumentId_;
			newAbnormalData.level = i;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_bidSideTradeFullMap[instrumentId_] = newAbnormalData.id;
			abnormalFlag = true;
		}
		if (newData.askSideTraded[i] >= newData.askSideAllowed[i] && newData.askSideTraded[i]
			&& (!_askSideTradeFullMap.contains(instrumentId_) || _askSideTradeFullMap[instrumentId_] == -1))
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TRADE_FULL;
			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "卖方成交打满: limit=" + QString::number(newData.askSideAllowed[i]) + ", traded=" + QString::number(newData.askSideTraded[i]);
			newAbnormalData.instrumentId = instrumentId_;
			newAbnormalData.level = i;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_askSideTradeFullMap[instrumentId_] = newAbnormalData.id;
			abnormalFlag = true;
		}
		if (newData.retries[i] >= newData.maxRetries[i] && newData.retries[i]
			&&(!_retryFullMap.contains(instrumentId_) || _retryFullMap[instrumentId_] == -1))
		{
// 			AbnormalNoticeData newAbnormalData;
// 			newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
// 			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
// 			newAbnormalData.status = AbnormalStatus::UNHANDLED;
// 			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
// 			newAbnormalData.message = "retry打满: limit=" + QString::number(newData.maxRetries[i]) + ", retry=" + QString::number(newData.retries[i]);
// 			newAbnormalData.instrumentId = instrumentId_;
// 			newAbnormalData.level = i;
// 			newAbnormalData.id = _data.size();
// 			beginResetModel();
// 			_data.push_back(newAbnormalData);
// 			endResetModel();
// 			_retryFullMap[instrumentId_] = newAbnormalData.id;
// 			abnormalFlag = true;
			 
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				// 期权
				QString tenureId = getKey(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate);
				_retryFullTenureMap[tenureId].insert(instrumentId_);
				if (_retryFullTenureIdMap.contains(tenureId))
				{
					auto& abnormalData = _data[_retryFullTenureIdMap[tenureId]];
					abnormalData.status = AbnormalStatus::UNHANDLED;
					abnormalData.noticeTimestamp = QDateTime::currentDateTime();
					abnormalData.message = "retry打满: limit=" + QString::number(newData.maxRetries[i]) + ", retry=" + QString::number(newData.retries[i]);
					abnormalData.level = i;

				}
				else {
					AbnormalNoticeData newAbnormalData;
					newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
					newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
					newAbnormalData.status = AbnormalStatus::UNHANDLED;
					newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
					newAbnormalData.message = "retry打满: limit=" + QString::number(newData.maxRetries[i]) + ", retry=" + QString::number(newData.retries[i]);
					newAbnormalData.instrumentId = tenureId;
					newAbnormalData.level = i;
					newAbnormalData.id = _data.size();
					beginResetModel();
					_data.push_back(newAbnormalData);
					endResetModel();
					_retryFullTenureIdMap[tenureId] = newAbnormalData.id;
				}
				_retryFullMap[instrumentId_] = _retryFullTenureIdMap[tenureId];
			}
			else  {
				// 期货
				AbnormalNoticeData newAbnormalData;
				newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
				newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
				newAbnormalData.status = AbnormalStatus::UNHANDLED;
				newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
				newAbnormalData.message = "retry打满: limit=" + QString::number(newData.maxRetries[i]) + ", retry=" + QString::number(newData.retries[i]);
				newAbnormalData.instrumentId = instrumentId_;
				newAbnormalData.level = i;
				newAbnormalData.id = _data.size();
				beginResetModel();
				_data.push_back(newAbnormalData);
				endResetModel();
				_retryFullMap[instrumentId_] = newAbnormalData.id;

			}
			abnormalFlag = true;
		}
	}
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::deleteIns(QString instrumentId_)
{
	if (_bidSideTradeFullMap.contains(instrumentId_) && _bidSideTradeFullMap[instrumentId_] != -1)
	{
		beginResetModel();
		auto& abnormalData = _data[_bidSideTradeFullMap[instrumentId_]];
		abnormalData.status = AbnormalStatus::HANDLED;
		abnormalData.relieveTimestamp = QDateTime::currentDateTime();
		endResetModel();
		_bidSideTradeFullMap[instrumentId_] = -1;
	}
	if (_askSideTradeFullMap.contains(instrumentId_) && _askSideTradeFullMap[instrumentId_] != -1)
	{
		beginResetModel();
		auto& abnormalData = _data[_askSideTradeFullMap[instrumentId_]];
		abnormalData.status = AbnormalStatus::HANDLED;
		abnormalData.relieveTimestamp = QDateTime::currentDateTime();
		endResetModel();
		_askSideTradeFullMap[instrumentId_] = -1;
	}
	if (_retryFullMap.contains(instrumentId_) && _retryFullMap[instrumentId_] != -1)
	{
		auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
		if (!pInstrument) {
			beginResetModel();
			auto& abnormalData = _data[_retryFullMap[instrumentId_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_retryFullMap[instrumentId_] = -1;
			return;
		}

		if (pInstrument->instrumentType == InstrumentType::Options) {
			QString tenureId = getKey(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate);
			_retryFullTenureMap[tenureId].remove(instrumentId_);
			if (_retryFullTenureMap[tenureId].empty())
			{
				beginResetModel();
				auto& abnormalData = _data[_retryFullMap[instrumentId_]];
				abnormalData.status = AbnormalStatus::HANDLED;
				abnormalData.relieveTimestamp = QDateTime::currentDateTime();
				endResetModel();
			} 
		}
		else {
			beginResetModel();
			auto& abnormalData = _data[_retryFullMap[instrumentId_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
		}
		_retryFullMap[instrumentId_] = -1;
	}
}

void AbnormalNoticeDataModel::initTenure(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
{
	auto obligationData = ObligationStaterModel::getInstance().getStatData(exchangeId_, underlyingId_, expiryDate_);
	if (obligationData.type != ObligationData::Type::EXPIRY)
	{
		return;
	}
	QString tenureId = getKey(exchangeId_, underlyingId_, expiryDate_);
	auto& newData = _tenureConditionMap[tenureId];
	newData.obligationPercent = obligationData.obligationPercent;

	auto expiryData = InstrumentDataModel::getInstance().getExpiryById(exchangeId_, underlyingId_, expiryDate_);
	if (!expiryData)
	{
		return;
	}
	newData.panicModeMultiplier = expiryData->panicModeMultiplier;

	auto fitCond = VolatilityManagerModel::getInstance().getAppliedCurveFitCondition(exchangeId_, underlyingId_, expiryDate_);
	newData.isSuccessFit = fitCond.first;
	newData.isAutoFit = fitCond.second;

	bool abnormalFlag = false;
	if (isObligationPercentAbnormal(newData.obligationPercent)
		&& (!_obligationPercentLowMap.contains(tenureId) || _obligationPercentLowMap[tenureId] == -1))
	{
		AbnormalNoticeData newAbnormalData;
		newAbnormalData.type = AbnormalNoticeType::OBLIGATION_PERCENT_LOW;
		newAbnormalData.source = ClientInformationSource::OBLIGATION_STATER;
		newAbnormalData.status = AbnormalStatus::UNHANDLED;
		newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
		newAbnormalData.message = "连续瞬时义务小于80%";
		newAbnormalData.instrumentId = tenureId;
		newAbnormalData.id = _data.size();
		beginResetModel();
		_data.push_back(newAbnormalData);
		endResetModel();
		_obligationPercentLowMap[tenureId] = newAbnormalData.id;
		//abnormalFlag = true;
	}
	if (isPanicMultiplierAbnormal(newData.panicModeMultiplier)
		&& (!_panicModeMap.contains(tenureId) || _panicModeMap[tenureId] == -1))
	{
		AbnormalNoticeData newAbnormalData;
		newAbnormalData.type = AbnormalNoticeType::PANIC_MODE;
		newAbnormalData.source = ClientInformationSource::EXPIRY_SETTING;
		newAbnormalData.status = AbnormalStatus::UNHANDLED;
		newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
		newAbnormalData.message = "触发PanicMode";
		newAbnormalData.instrumentId = tenureId;
		newAbnormalData.id = _data.size();
		beginResetModel();
		_data.push_back(newAbnormalData);
		endResetModel();
		_panicModeMap[tenureId] = newAbnormalData.id;
		abnormalFlag = true;
	}
	if (isFitConditionAbnormal(newData.isSuccessFit, newData.isAutoFit)
		&& (!_volNotFitMap.contains(tenureId) || _volNotFitMap[tenureId] == -1))
	{
		AbnormalNoticeData newAbnormalData;
		newAbnormalData.type = AbnormalNoticeType::VOLATILITY_CURVE_NOT_FIT;
		newAbnormalData.source = ClientInformationSource::VOLATILITY_MANAGER;
		newAbnormalData.status = AbnormalStatus::UNHANDLED;
		newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
		newAbnormalData.message = "曲线处于非拟合状态";
		newAbnormalData.instrumentId = tenureId;
		newAbnormalData.id = _data.size();
		beginResetModel();
		_data.push_back(newAbnormalData);
		endResetModel();
		_volNotFitMap[tenureId] = newAbnormalData.id;
		abnormalFlag = true;
	}
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::initUnderlying(ExchangeId exchangeId_, QString underlyingId_)
{
	auto obligationData = ObligationStaterModel::getInstance().getUnderlyingStatData(exchangeId_, underlyingId_);
	if (obligationData.type != ObligationData::Type::UNDERLYING)
	{
		return;
	}
	auto& newData = _underlyingConditionMap[underlyingId_];
	newData.orderSentNum = obligationData.totalOrderSentCount;
	newData.passedTime = getTradingPassedTime(exchangeId_);

	bool abnormalFlag = false;
	auto& [totalAbnormal, timeRatioAbnormal] = isSentOrderNumAbnormal(exchangeId_, newData.passedTime, newData.orderSentNum);
	if (totalAbnormal
		&& (!_totalSentOrderAlertMap.contains(underlyingId_) || _totalSentOrderAlertMap[underlyingId_] == -1))
	{
		AbnormalNoticeData newAbnormalData;
		newAbnormalData.type = AbnormalNoticeType::TOTAL_ORDER_SENT_ALERT;
		newAbnormalData.source = ClientInformationSource::OBLIGATION_STATER;
		newAbnormalData.status = AbnormalStatus::UNHANDLED;
		newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
		newAbnormalData.message = "本交易日报单数已超限额80%";
		newAbnormalData.instrumentId = underlyingId_;
		newAbnormalData.id = _data.size();
		beginResetModel();
		_data.push_back(newAbnormalData);
		endResetModel();
		_totalSentOrderAlertMap[underlyingId_] = newAbnormalData.id;
	}
	if (timeRatioAbnormal
		&& (!_timeRatioSentOrderAlertMap.contains(underlyingId_) || _timeRatioSentOrderAlertMap[underlyingId_] == -1))
	{
		AbnormalNoticeData newAbnormalData;
		newAbnormalData.type = AbnormalNoticeType::TIMERATIO_ORDER_SENT_ALERT;
		newAbnormalData.source = ClientInformationSource::OBLIGATION_STATER;
		newAbnormalData.status = AbnormalStatus::UNHANDLED;
		newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
		newAbnormalData.message = "当前报单数已超时间等比例限额";
		newAbnormalData.instrumentId = underlyingId_;
		newAbnormalData.id = _data.size();
		beginResetModel();
		_data.push_back(newAbnormalData);
		endResetModel();
		_timeRatioSentOrderAlertMap[underlyingId_] = newAbnormalData.id;
	}
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setBidSideTraded(QString instrumentId_, int level_, int bidSideTraded_)
{
	if (!_instrumentConditionMap.contains(instrumentId_))
	{
		initIns(instrumentId_);
		return;
	}

	auto& insCond = _instrumentConditionMap[instrumentId_];
	auto oldValue = insCond.bidSideTraded[level_];
	auto limit = insCond.bidSideAllowed[level_];

	bool abnormalFlag = false;
	if (oldValue < limit && bidSideTraded_ >= limit && bidSideTraded_)
	{
		if (!_bidSideTradeFullMap.contains(instrumentId_) || _bidSideTradeFullMap[instrumentId_] == -1)
		{			
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TRADE_FULL;
			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "买方成交打满: limit=" + QString::number(limit) + ", traded=" + QString::number(bidSideTraded_);
			newAbnormalData.instrumentId = instrumentId_;
			newAbnormalData.level = level_;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_bidSideTradeFullMap[instrumentId_] = newAbnormalData.id;
			abnormalFlag = true;
		}
	}
	else if (oldValue >= limit && bidSideTraded_ < limit)
	{
		if (_bidSideTradeFullMap.contains(instrumentId_) && _bidSideTradeFullMap[instrumentId_] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_bidSideTradeFullMap[instrumentId_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_bidSideTradeFullMap[instrumentId_] = -1;
		}
	}
	insCond.bidSideTraded[level_] = bidSideTraded_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setAskSideTraded(QString instrumentId_, int level_, int askSideTraded_)
{
	if (!_instrumentConditionMap.contains(instrumentId_))
	{
		initIns(instrumentId_);
		return;
	}

	auto& insCond = _instrumentConditionMap[instrumentId_];
	auto oldValue = insCond.askSideTraded[level_];
	auto limit = insCond.askSideAllowed[level_];

	bool abnormalFlag = false;
	if (oldValue < limit && askSideTraded_ >= limit && askSideTraded_)
	{
		if (!_askSideTradeFullMap.contains(instrumentId_) || _askSideTradeFullMap[instrumentId_] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TRADE_FULL;
			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "卖方成交打满: limit=" + QString::number(limit) + ", traded=" + QString::number(askSideTraded_);
			newAbnormalData.instrumentId = instrumentId_;
			newAbnormalData.level = level_;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_askSideTradeFullMap[instrumentId_] = newAbnormalData.id;
			abnormalFlag = true;
		}
	}
	else if (oldValue >= limit && askSideTraded_ < limit)
	{
		if (_askSideTradeFullMap.contains(instrumentId_) && _askSideTradeFullMap[instrumentId_] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_askSideTradeFullMap[instrumentId_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_askSideTradeFullMap[instrumentId_] = -1;
		}
	}
	insCond.askSideTraded[level_] = askSideTraded_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setBidSideAllowed(QString instrumentId_, int level_, int bidSideAllowed_)
{
	if (!_instrumentConditionMap.contains(instrumentId_))
	{
		initIns(instrumentId_);
		return;
	}

	auto& insCond = _instrumentConditionMap[instrumentId_];
	auto oldLimit = insCond.bidSideAllowed[level_];
	auto value = insCond.bidSideTraded[level_];

	bool abnormalFlag = false;
	if (value < oldLimit && value >= bidSideAllowed_ && value)
	{
		if (!_bidSideTradeFullMap.contains(instrumentId_) || _bidSideTradeFullMap[instrumentId_] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TRADE_FULL;
			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "买方成交打满: limit=" + QString::number(bidSideAllowed_) + ", traded=" + QString::number(value);
			newAbnormalData.instrumentId = instrumentId_;
			newAbnormalData.level = level_;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_bidSideTradeFullMap[instrumentId_] = newAbnormalData.id;
			abnormalFlag = true;
		}
	}
	else if (value >= oldLimit && value < bidSideAllowed_)
	{
		if (_bidSideTradeFullMap.contains(instrumentId_) && _bidSideTradeFullMap[instrumentId_] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_bidSideTradeFullMap[instrumentId_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_bidSideTradeFullMap[instrumentId_] = -1;
		}
	}
	insCond.bidSideAllowed[level_] = bidSideAllowed_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setAskSideAllowed(QString instrumentId_, int level_, int askSideAllowed_)
{
	if (!_instrumentConditionMap.contains(instrumentId_))
	{
		initIns(instrumentId_);
		return;
	}

	auto& insCond = _instrumentConditionMap[instrumentId_];
	auto oldLimit = insCond.askSideAllowed[level_];
	auto value = insCond.askSideTraded[level_];

	bool abnormalFlag = false;
	if (value < oldLimit && value >= askSideAllowed_ && value)
	{
		if (!_askSideTradeFullMap.contains(instrumentId_) || _askSideTradeFullMap[instrumentId_] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TRADE_FULL;
			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "卖方成交打满: limit=" + QString::number(askSideAllowed_) + ", traded=" + QString::number(value);
			newAbnormalData.instrumentId = instrumentId_;
			newAbnormalData.level = level_;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_askSideTradeFullMap[instrumentId_] = newAbnormalData.id;
			abnormalFlag = true;
		}
	}
	else if (value >= oldLimit && value < askSideAllowed_)
	{
		if (_askSideTradeFullMap.contains(instrumentId_) && _askSideTradeFullMap[instrumentId_] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_askSideTradeFullMap[instrumentId_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_askSideTradeFullMap[instrumentId_] = -1;
		}
	}
	insCond.askSideAllowed[level_] = askSideAllowed_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setRetries(QString instrumentId_, int level_, int retries_)
{
	if (!_instrumentConditionMap.contains(instrumentId_))
	{
		initIns(instrumentId_);
		return;
	}

	auto& insCond = _instrumentConditionMap[instrumentId_];
	auto oldValue = insCond.retries[level_];
	auto limit = insCond.maxRetries[level_];

    auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
    if (!pInstrument) return;
    QString tenureId = getKey(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate);
	bool abnormalFlag = false;
	if (oldValue < limit && retries_ >= limit && retries_)
	{
		if (!_retryFullMap.contains(instrumentId_) || _retryFullMap[instrumentId_] == -1)
		{
//			AbnormalNoticeData newAbnormalData;
//			newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
//			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
//			newAbnormalData.status = AbnormalStatus::UNHANDLED;
//			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
//			newAbnormalData.message = "retry打满: limit=" + QString::number(limit) + ", retry=" + QString::number(retries_);
//			newAbnormalData.instrumentId = instrumentId_;
//			newAbnormalData.level = level_;
//			newAbnormalData.id = _data.size();
//			beginResetModel();
//			_data.push_back(newAbnormalData);
//			endResetModel();
//			_retryFullMap[instrumentId_] = newAbnormalData.id;
//			abnormalFlag = true;

			if (pInstrument->instrumentType == InstrumentType::Options) {
				_retryFullTenureMap[tenureId].insert(instrumentId_);
				if (_retryFullTenureIdMap.contains(tenureId))
				{
					auto& abnormalData = _data[_retryFullTenureIdMap[tenureId]];
					abnormalData.status = AbnormalStatus::UNHANDLED;
					abnormalData.noticeTimestamp = QDateTime::currentDateTime();
					abnormalData.message = "retry打满: limit=" + QString::number(limit) + ", retry=" + QString::number(retries_);
					abnormalData.level = level_;
				}
				else {
					AbnormalNoticeData newAbnormalData;
					newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
					newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
					newAbnormalData.status = AbnormalStatus::UNHANDLED;
					newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
					newAbnormalData.message = "retry打满: limit=" + QString::number(limit) + ", retry=" + QString::number(retries_);
					newAbnormalData.instrumentId = tenureId;
					newAbnormalData.level = level_;
					newAbnormalData.id = _data.size();
					beginResetModel();
					_data.push_back(newAbnormalData);
					endResetModel();
					_retryFullTenureIdMap[tenureId] = newAbnormalData.id;
				}
				_retryFullMap[instrumentId_] = _retryFullTenureIdMap[tenureId];

			}
			else {
				AbnormalNoticeData newAbnormalData;
				newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
				newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
				newAbnormalData.status = AbnormalStatus::UNHANDLED;
				newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
				newAbnormalData.message = "retry打满: limit=" + QString::number(limit) + ", retry=" + QString::number(retries_);
				newAbnormalData.instrumentId = instrumentId_;
				newAbnormalData.level = level_;
				newAbnormalData.id = _data.size();
				beginResetModel();
				_data.push_back(newAbnormalData);
				endResetModel();
				_retryFullMap[instrumentId_] = newAbnormalData.id;
			}
            abnormalFlag = true;

		}
	}
	else if (oldValue >= limit && retries_ < limit)
	{
		if (_retryFullMap.contains(instrumentId_) && _retryFullMap[instrumentId_] != -1)
		{
			if (pInstrument->instrumentType == InstrumentType::Options) {
				_retryFullTenureMap[tenureId].remove(instrumentId_);
				if (_retryFullTenureMap[tenureId].empty())
				{
					beginResetModel();
					auto& abnormalData = _data[_retryFullMap[instrumentId_]];
					abnormalData.status = AbnormalStatus::HANDLED;
					abnormalData.relieveTimestamp = QDateTime::currentDateTime();
					endResetModel();
				}

			}
			else {
				beginResetModel();
				auto& abnormalData = _data[_retryFullMap[instrumentId_]];
				abnormalData.status = AbnormalStatus::HANDLED;
				abnormalData.relieveTimestamp = QDateTime::currentDateTime();
				endResetModel();

			}
            _retryFullMap[instrumentId_] = -1;
		}
	}
	insCond.retries[level_] = retries_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setMaxRetries(QString instrumentId_, int level_, int maxRetries_)
{
	if (!_instrumentConditionMap.contains(instrumentId_))
	{
		initIns(instrumentId_);
		return;
	}

	auto& insCond = _instrumentConditionMap[instrumentId_];
	auto oldLimit = insCond.maxRetries[level_];
	auto value = insCond.retries[level_];

    auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
    if (!pInstrument) return;
    QString tenureId = getKey(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate);
	bool abnormalFlag = false;
	if (value < oldLimit && value >= maxRetries_ && value)
	{
		if (!_retryFullMap.contains(instrumentId_) || _retryFullMap[instrumentId_] == -1)
		{
//			AbnormalNoticeData newAbnormalData;
//			newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
//			newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
//			newAbnormalData.status = AbnormalStatus::UNHANDLED;
//			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
//			newAbnormalData.message = "retry打满: limit=" + QString::number(maxRetries_) + ", retry=" + QString::number(value);
//			newAbnormalData.instrumentId = instrumentId_;
//			newAbnormalData.level = level_;
//			newAbnormalData.id = _data.size();
//			beginResetModel();
//			_data.push_back(newAbnormalData);
//			endResetModel();
//			_retryFullMap[instrumentId_] = newAbnormalData.id;
//			abnormalFlag = true;

			if (pInstrument->instrumentType == InstrumentType::Options) {

				_retryFullTenureMap[tenureId].insert(instrumentId_);
				if (_retryFullTenureIdMap.contains(tenureId))
				{
					auto& abnormalData = _data[_retryFullTenureIdMap[tenureId]];
					abnormalData.status = AbnormalStatus::UNHANDLED;
					abnormalData.noticeTimestamp = QDateTime::currentDateTime();
					abnormalData.message = "retry打满: limit=" + QString::number(maxRetries_) + ", retry=" + QString::number(value);
					abnormalData.level = level_;
				}
				else {
					AbnormalNoticeData newAbnormalData;
					newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
					newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
					newAbnormalData.status = AbnormalStatus::UNHANDLED;
					newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
					newAbnormalData.message = "retry打满: limit=" + QString::number(maxRetries_) + ", retry=" + QString::number(value);
					newAbnormalData.instrumentId = tenureId;
					newAbnormalData.level = level_;
					newAbnormalData.id = _data.size();
					beginResetModel();
					_data.push_back(newAbnormalData);
					endResetModel();
					_retryFullTenureIdMap[tenureId] = newAbnormalData.id;
				}
				_retryFullMap[instrumentId_] = _retryFullTenureIdMap[tenureId];
			}
			else {
				AbnormalNoticeData newAbnormalData;
				newAbnormalData.type = AbnormalNoticeType::RETRY_FULL;
				newAbnormalData.source = ClientInformationSource::TRADING_PAGE;
				newAbnormalData.status = AbnormalStatus::UNHANDLED;
				newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
				newAbnormalData.message = "retry打满: limit=" + QString::number(maxRetries_) + ", retry=" + QString::number(value);
				newAbnormalData.instrumentId = instrumentId_;
				newAbnormalData.level = level_;
				newAbnormalData.id = _data.size();
				beginResetModel();
				_data.push_back(newAbnormalData);
				endResetModel();
				_retryFullMap[instrumentId_] = newAbnormalData.id;
			}
            abnormalFlag = true;
		}
	}
	else if (value >= oldLimit && value < maxRetries_)
	{
		if (_retryFullMap.contains(instrumentId_) && _retryFullMap[instrumentId_] != -1)
		{
			if (pInstrument->instrumentType == InstrumentType::Options) {
				_retryFullTenureMap[tenureId].remove(instrumentId_);
				if (_retryFullTenureMap[tenureId].empty()) {
					beginResetModel();
					auto& abnormalData = _data[_retryFullMap[instrumentId_]];
					abnormalData.status = AbnormalStatus::HANDLED;
					abnormalData.relieveTimestamp = QDateTime::currentDateTime();
					endResetModel();
				}
			}
			else {
				beginResetModel();
				auto& abnormalData = _data[_retryFullMap[instrumentId_]];
				abnormalData.status = AbnormalStatus::HANDLED;
				abnormalData.relieveTimestamp = QDateTime::currentDateTime();
				endResetModel();
			}
            _retryFullMap[instrumentId_] = -1;
		}
	}
	insCond.maxRetries[level_] = maxRetries_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setObligationPercents(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, std::optional<double> obligationPercents_)
{
	QString tenureId = getKey(exchangeId_, underlyingId_, expiryDate_);
	if (!_tenureConditionMap.contains(tenureId))
	{
		initTenure(exchangeId_, underlyingId_, expiryDate_);
		return;
	}

	auto& tenureCond = _tenureConditionMap[tenureId];
	auto oldAbnormalFlag = isObligationPercentAbnormal(tenureCond.obligationPercent);
	auto newAbnormalFlag = isObligationPercentAbnormal(obligationPercents_);

	bool abnormalFlag = false;
	if (!oldAbnormalFlag && newAbnormalFlag)
	{
		if (!_obligationPercentLowMap.contains(tenureId) || _obligationPercentLowMap[tenureId] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::OBLIGATION_PERCENT_LOW;
			newAbnormalData.source = ClientInformationSource::OBLIGATION_STATER;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "连续瞬时义务小于80%";
			newAbnormalData.instrumentId = tenureId;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_obligationPercentLowMap[tenureId] = newAbnormalData.id;
			//abnormalFlag = true;
		}
	}
	else if (oldAbnormalFlag && !newAbnormalFlag)//如果某期限持续变为回应，nan应视为解除异常
	{
		if (_obligationPercentLowMap.contains(tenureId) && _obligationPercentLowMap[tenureId] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_obligationPercentLowMap[tenureId]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_obligationPercentLowMap[tenureId] = -1;
		}
	}
	tenureCond.obligationPercent = obligationPercents_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setPanicModeMultiplier(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int panicModeMultiplier_)
{
	QString tenureId = getKey(exchangeId_, underlyingId_, expiryDate_);
	if (!_tenureConditionMap.contains(tenureId))
	{
		initTenure(exchangeId_, underlyingId_, expiryDate_);
		return;
	}

	auto& tenureCond = _tenureConditionMap[tenureId];
	auto oldAbnormalFlag = isPanicMultiplierAbnormal(tenureCond.panicModeMultiplier);
	auto newAbnormalFlag = isPanicMultiplierAbnormal(panicModeMultiplier_);

	bool abnormalFlag = false;
	if (!oldAbnormalFlag && newAbnormalFlag)
	{
		if (!_panicModeMap.contains(tenureId) || _panicModeMap[tenureId] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::PANIC_MODE;
			newAbnormalData.source = ClientInformationSource::EXPIRY_SETTING;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "触发PanicMode";
			newAbnormalData.instrumentId = tenureId;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_panicModeMap[tenureId] = newAbnormalData.id;
			abnormalFlag = true;
		}
	}
	else if (oldAbnormalFlag && !newAbnormalFlag)
	{
		if (_panicModeMap.contains(tenureId) && _panicModeMap[tenureId] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_panicModeMap[tenureId]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_panicModeMap[tenureId] = -1;
		}
	}
	tenureCond.panicModeMultiplier = panicModeMultiplier_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setNonContinuousQuote(QString instrumentId_) {  
		if (!_nonContinuousMap.contains(instrumentId_))
		{
			auto& pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
			if (pInstrument 
				&& InstrumentDataModel::getInstance().isNonContinuousExpiryDate(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate))
			{
				// 有可能单个合约非持续报价，同一期限下其他合约持续报价
				_nonContinuousMap[instrumentId_]
					= getKey(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate);
			}
// 			else {
// 				_nonContinuousMap[instrumentId_] = QString();
// 			}
		} 

		QString tenureId = _nonContinuousMap[instrumentId_];
		if (tenureId.isEmpty())
		{
			return;
		}
		 
// 		int row = 0;
// 		for (AbnormalNoticeData& abnormalData : _data)
// 		{
// 			if (abnormalData.type == AbnormalNoticeType::NON_CONTINUOUS_QUOTE
// 				&& abnormalData.instrumentId == tenureId)
// 			{
// 				beginResetModel();
// 				abnormalData.status = AbnormalStatus::UNHANDLED; // 询价不是异常
// 				abnormalData.noticeTimestamp = QDateTime::currentDateTime();
// 				endResetModel();
// // 				emit dataChanged(index(row, 0)
// // 					, index(row, static_cast<int>(AbnormalNoticeColumnHeader::Count))); 
// 				return;
// 			}
// 			++row;
// 		}

		//  [9/7/2020 liujl5]
		if (_nonTenureIdToIndexMap.contains(tenureId))
		{
			int row = _nonTenureIdToIndexMap[tenureId];
			if (row < _data.size())
			{
				AbnormalNoticeData& abnormalData = _data[row];  
				// 二次确认
				if (abnormalData.type == AbnormalNoticeType::NON_CONTINUOUS_QUOTE
					&& abnormalData.instrumentId == tenureId) {
					AbnormalStatus oldStatus = abnormalData.status;
					abnormalData.status = AbnormalStatus::UNHANDLED;
					abnormalData.noticeTimestamp = QDateTime::currentDateTime();
					emit dataChanged(index(row, 0)
						, index(row, static_cast<int>(AbnormalNoticeColumnHeader::Count)));

					if (oldStatus != AbnormalStatus::UNHANDLED)
					{
						++_nonContinuousUnHandledCount;
					}
					return; 
				}
				
			}
		}

		AbnormalNoticeData newAbnormalData;
		newAbnormalData.type = AbnormalNoticeType::NON_CONTINUOUS_QUOTE;
		newAbnormalData.source = ClientInformationSource::VOLATILITY_MANAGER;
		newAbnormalData.status = AbnormalStatus::UNHANDLED; // 询价不是异常
		newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
		newAbnormalData.message = "非持续报价";
		newAbnormalData.instrumentId = tenureId;
		newAbnormalData.id = _data.size();
		beginResetModel();
		_data.push_back(newAbnormalData);
		endResetModel();

		// 优化 [9/7/2020 liujl5]
		_nonTenureIdToIndexMap[tenureId] = newAbnormalData.id;
		++_nonContinuousUnHandledCount;


}
void AbnormalNoticeDataModel::timeout() {

	// 根据标识位判断是否进行下一步判断 [9/7/2020 liujl5]
	if (_nonContinuousUnHandledCount <= 0)
	{
		return;
	}
	
	bool state_changed = false;
	QDateTime current = QDateTime::currentDateTime();
	for (auto row : _nonTenureIdToIndexMap.values())
	{
		if (row < _data.size()) {
			AbnormalNoticeData& abnormalData = _data[row];
			if (abnormalData.type == AbnormalNoticeType::NON_CONTINUOUS_QUOTE
				&& abnormalData.status == AbnormalStatus::UNHANDLED) { 
				if (abnormalData.noticeTimestamp.msecsTo(current) >= 60000/*30000*/)
				{
					abnormalData.status = AbnormalStatus::HANDLED;
					abnormalData.relieveTimestamp = current; 
					--_nonContinuousUnHandledCount;
					state_changed = true;

// 					emit dataChanged(index(row, 0)
// 						, index(row, static_cast<int>(AbnormalNoticeColumnHeader::Count)));
				}
			} 
		} 
	}

	// 用dataChanged,proxmodel能正常刷新，但没有重过滤；要想invalidateFilter只能resetModel。 [9/9/2020 liujl5]	 
	if (state_changed)
	{
		beginResetModel();
		endResetModel();
	}   
}

void AbnormalNoticeDataModel::setVolatilityFitCondition(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, bool isSuccesFit_, bool isAutoFit_)
{
	auto tenureId = getKey(exchangeId_, underlyingId_, expiryDate_);
	if (!_tenureConditionMap.contains(tenureId))
	{
		initTenure(exchangeId_, underlyingId_, expiryDate_);
		return;
	}
	
	auto& tenureCond = _tenureConditionMap[tenureId];
	auto oldAbnormalFlag = isFitConditionAbnormal(tenureCond.isSuccessFit, tenureCond.isAutoFit);
	auto newAbnormalFlag = isFitConditionAbnormal(isSuccesFit_, isAutoFit_);

	bool abnormalFlag = false;
	if (!oldAbnormalFlag && newAbnormalFlag)
	{
		if (!_volNotFitMap.contains(tenureId) || _volNotFitMap[tenureId] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::VOLATILITY_CURVE_NOT_FIT;
			newAbnormalData.source = ClientInformationSource::VOLATILITY_MANAGER;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "曲线处于非拟合状态";
			newAbnormalData.instrumentId = tenureId;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_volNotFitMap[tenureId] = newAbnormalData.id;
			abnormalFlag = true;
		}
	}
	else if (oldAbnormalFlag && !newAbnormalFlag)
	{
		if (_volNotFitMap.contains(tenureId) && _volNotFitMap[tenureId] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_volNotFitMap[tenureId]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_volNotFitMap[tenureId] = -1;
		}
	}
	tenureCond.isSuccessFit = isSuccesFit_;
	tenureCond.isAutoFit = isAutoFit_;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

void AbnormalNoticeDataModel::setSentOrderNum(ExchangeId exchange_, QString underlying_, int sentOrderNum)
{
	if (!_underlyingConditionMap.contains(underlying_))
	{
		initUnderlying(exchange_, underlying_);
		return;
	}

	auto& underCond = _underlyingConditionMap[underlying_];
	auto& [oldTotalAbnormal, oldTimeRatioAbnormal] = isSentOrderNumAbnormal(exchange_, underCond.passedTime, underCond.orderSentNum);
	auto passedTime = getTradingPassedTime(exchange_);
	auto& [totalAbnormal, timeRatioAbnormal] = isSentOrderNumAbnormal(exchange_, passedTime, sentOrderNum);
	
	bool abnormalFlag = false;
	if (!oldTotalAbnormal && totalAbnormal)
	{
		if (!_totalSentOrderAlertMap.contains(underlying_) || _totalSentOrderAlertMap[underlying_] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TOTAL_ORDER_SENT_ALERT;
			newAbnormalData.source = ClientInformationSource::OBLIGATION_STATER;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "本交易日报单数已超限额80%";
			newAbnormalData.instrumentId = underlying_;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_totalSentOrderAlertMap[underlying_] = newAbnormalData.id;
		}
	}
	else if (oldTotalAbnormal && !totalAbnormal)
	{
		if (_totalSentOrderAlertMap.contains(underlying_) && _totalSentOrderAlertMap[underlying_] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_totalSentOrderAlertMap[underlying_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_totalSentOrderAlertMap[underlying_] = -1;
		}
	}
	if (!oldTimeRatioAbnormal && timeRatioAbnormal)
	{
		if (!_timeRatioSentOrderAlertMap.contains(underlying_) || _timeRatioSentOrderAlertMap[underlying_] == -1)
		{
			AbnormalNoticeData newAbnormalData;
			newAbnormalData.type = AbnormalNoticeType::TIMERATIO_ORDER_SENT_ALERT;
			newAbnormalData.source = ClientInformationSource::OBLIGATION_STATER;
			newAbnormalData.status = AbnormalStatus::UNHANDLED;
			newAbnormalData.noticeTimestamp = QDateTime::currentDateTime();
			newAbnormalData.message = "当前报单数已超时间等比例限额";
			newAbnormalData.instrumentId = underlying_;
			newAbnormalData.id = _data.size();
			beginResetModel();
			_data.push_back(newAbnormalData);
			endResetModel();
			_timeRatioSentOrderAlertMap[underlying_] = newAbnormalData.id;
		}
	}
	else if (oldTimeRatioAbnormal && !timeRatioAbnormal)
	{
		if (_timeRatioSentOrderAlertMap.contains(underlying_) && _timeRatioSentOrderAlertMap[underlying_] != -1)
		{
			beginResetModel();
			auto& abnormalData = _data[_timeRatioSentOrderAlertMap[underlying_]];
			abnormalData.status = AbnormalStatus::HANDLED;
			abnormalData.relieveTimestamp = QDateTime::currentDateTime();
			endResetModel();
			_timeRatioSentOrderAlertMap[underlying_] = -1;
		}
	}
	underCond.passedTime = passedTime;
	underCond.orderSentNum = sentOrderNum;
	if (abnormalFlag)
	{
		showAbnormalWindow();
	}
}

QList<QString> AbnormalNoticeDataModel::getUnhandledInstruments()
{
	QSet<QString> instruments;
	for (auto& data : _data)
	{
		if (data.status == AbnormalStatus::UNHANDLED)
		{
			instruments.insert(data.instrumentId);
		}
	}
	QList<QString> ret;
	ret.fromSet(instruments);
	return ret;
}

void AbnormalNoticeDataModel::showAbnormalWindow()
{
	//auto& abnormalNoticeWindow = AbnormalNoticeWindow::getInstance();
	//if (!abnormalNoticeWindow.isHidden())
	//{
	//	if (abnormalNoticeWindow.isMinimized()) 
	//	{
	//		abnormalNoticeWindow.showNormal();
	//	}
	//	//abnormalNoticeWindow.activateWindow();
	//	//abnormalNoticeWindow.raise();
	//}
	emit warning();
}

void AbnormalNoticeDataModel::doHandle(int id_)
{
	auto& rowData = _data[id_];
	if (rowData.status == AbnormalStatus::UNHANDLED)
	{
		switch (rowData.type)
		{
		case AbnormalNoticeType::RETRY_FULL:
		{ 
// 			auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(rowData.instrumentId);
// 			if (pInstrument->instrumentType == InstrumentType::Options)
// 			{
// 				TradingPageFormMiniManager::getInstance().getTradingPageMini(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate, rowData.level)->pageShow();
// 			}
// 			else if (pInstrument->instrumentType == InstrumentType::Futures)
// 			{
// 				auto contractWindow = new ContractWindow(QStringList() << pInstrument->instrumentId);
// 				_contractWindows += contractWindow;
// 				contractWindow->show();
// 			}

			auto idList = rowData.instrumentId.split("-");
			if (idList.size() == 3)
			{	// 期权
				TradingPageFormMiniManager::getInstance().getTradingPageMini(ExchangeIdText.key(idList[0]), idList[1], QDate::fromString(idList[2], "yyyyMMdd"), rowData.level)->pageShow();
			}
			else {
				// 期货
				auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(rowData.instrumentId);
				if (pInstrument)
				{ 
					auto contractWindow = new ContractWindow(QStringList() << pInstrument->instrumentId);
					_contractWindows += contractWindow;
					contractWindow->show();
				}  
			}
		}
		break;
		case AbnormalNoticeType::TRADE_FULL:
		{
			auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(rowData.instrumentId);
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				TradingPageFormMiniManager::getInstance().getTradingPageMini(pInstrument->exchangeId, pInstrument->underlyingId, pInstrument->expiryDate, rowData.level)->pageShow();
			}
			else if (pInstrument->instrumentType == InstrumentType::Futures)
			{
				auto contractWindow = new ContractWindow(QStringList() << pInstrument->instrumentId);
				_contractWindows += contractWindow;
				contractWindow->show();
			}
		}
		break;
		case AbnormalNoticeType::OBLIGATION_PERCENT_LOW:
		{
			auto idList = rowData.instrumentId.split("-");
			if (idList.size() == 3)
			{
				TradingPageFormMiniManager::getInstance().getTradingPageMini(ExchangeIdText.key(idList[0]), idList[1], QDate::fromString(idList[2], "yyyyMMdd"), 0)->pageShow();
			}
		}
			break;
		case AbnormalNoticeType::VOLATILITY_CURVE_NOT_FIT:
		{
			auto idList = rowData.instrumentId.split("-");
			if (idList.size() == 3)
			{
				VolatilityManagerModel::getInstance().autoForceRefit(ExchangeIdText.key(idList[0]), idList[1], QDate::fromString(idList[2], "yyyyMMdd"));
			}
		}
		break;
		case AbnormalNoticeType::NON_CONTINUOUS_QUOTE:
		{
			// 询价弹框 [6/8/2020 liujl5]
			auto idList = rowData.instrumentId.split("-");
			if (idList.size() == 3)
			{
				VolatilityManagerModel::getInstance().autoForceRefit(ExchangeIdText.key(idList[0]), idList[1], QDate::fromString(idList[2], "yyyyMMdd"));

				AbnormalStatus oldStatus = rowData.status;
				rowData.status = AbnormalStatus::HANDLED; // 询价不是异常 
				rowData.relieveTimestamp = QDateTime::currentDateTime();
				if (oldStatus == AbnormalStatus::UNHANDLED) {
					beginResetModel();
					--_nonContinuousUnHandledCount;
					endResetModel();
				}
// 				emit dataChanged(index(id_, 0)
// 					, index(id_, static_cast<int>(AbnormalNoticeColumnHeader::Count)));
			} 
		}
		break;
		default:
			break;
		}
	} 
}

QString AbnormalNoticeDataModel::getKey(ExchangeId exchange_, QString underlying_, QDate expiryDate_)
{
	return ExchangeIdText[exchange_] + "-" + underlying_ + "-" + expiryDate_.toString("yyyyMMdd");
}

bool AbnormalNoticeDataModel::isPanicMultiplierAbnormal(int panicModeMultiplier_)
{
	return panicModeMultiplier_ > DOUBLE_MULTIPLIER;
}

bool AbnormalNoticeDataModel::isObligationPercentAbnormal(std::optional<double> obligationPercents_)
{
	return obligationPercents_ && *obligationPercents_ < 0.8;
}

bool AbnormalNoticeDataModel::isFitConditionAbnormal(bool isSuccessFit, bool isAutoFit)
{
	return !isSuccessFit && isAutoFit;
}

// total, timeratio
QPair<bool, bool> AbnormalNoticeDataModel::isSentOrderNumAbnormal(ExchangeId exchange_, int passedTime, int sentOrderNum)
{
	if (exchange_ == ExchangeId::SHFE)
	{
		int SHFESentOrderTotalLimit = 500000;
		int totalSentOrderAlertThreshold = 0.8*SHFESentOrderTotalLimit;
		int timeRatioSentOrderAlertThreshold = (double)passedTime / 20700 * SHFESentOrderTotalLimit;
		return QPair{ sentOrderNum > totalSentOrderAlertThreshold, sentOrderNum > timeRatioSentOrderAlertThreshold };
	}
	else
	{
		return QPair{ false, false };
	}
}

// 至23:00为止计算
int AbnormalNoticeDataModel::getTradingPassedTime(ExchangeId exchange_)
{
	auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(exchange_).time();
	int passedTime;
	if (exchangeTime > QTime(21, 0) && exchangeTime <= QTime(23, 0))
	{
		passedTime = QTime(21, 0).secsTo(exchangeTime);
	}
	else if (exchangeTime > QTime(23, 0) || exchangeTime <= QTime(9, 0))
	{
		passedTime = 7200;//120min
	}
	else if (exchangeTime > QTime(9, 0) && exchangeTime <= QTime(10, 15))
	{
		passedTime = QTime(9, 0).secsTo(exchangeTime) + 7200;
	}
	else if (exchangeTime > QTime(10, 15) && exchangeTime <= QTime(10, 30))
	{
		passedTime = 11700;//195min
	}
	else if (exchangeTime > QTime(10, 30) && exchangeTime <= QTime(11, 30))
	{
		passedTime = QTime(10, 30).secsTo(exchangeTime) + 11700;
	}
	else if (exchangeTime > QTime(11, 30) && exchangeTime <= QTime(13, 30))
	{
		passedTime = 15300;//255min
	}
	else if (exchangeTime > QTime(13, 30) && exchangeTime <= QTime(15, 0))
	{
		passedTime = QTime(13, 30).secsTo(exchangeTime) + 15300;
	}
	else if (exchangeTime > QTime(15, 0) && exchangeTime <= QTime(17, 0))
	{
		passedTime = 20700;//345min
	}
	else
	{
		passedTime = 0;
	}
	return passedTime;
}