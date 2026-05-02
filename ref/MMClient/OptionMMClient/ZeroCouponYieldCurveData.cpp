#include "ZeroCouponYieldCurveData.h"
#include "MessageService.h"
#include "ZeroCouponYieldCurves.h"

#include <chrono>
#include <thread>
#include <cassert>

#include <QSettings>
#include <QMessageBox>
#include <QAbstractButton>
#include <QCoreApplication>

using namespace std;
using namespace cms;

#define MAX_YIELD_CURVE_NUM (1<<7)
#define MAX_YIELD_CURVE_POINTS_NUM (1<<7)
#define CHAR_SMALL_SIZE 32

const QMap<ZeroCouponYieldCurveTableColumnHeader, QString> ZeroCouponYieldCurveDataModel::headerText
{
	{ ZeroCouponYieldCurveTableColumnHeader::ID, "ID" },
	{ ZeroCouponYieldCurveTableColumnHeader::RATE, "Rate" },
	{ ZeroCouponYieldCurveTableColumnHeader::DAYT, "DayT" },
	{ ZeroCouponYieldCurveTableColumnHeader::CONDITION, "isAvailable" },
};

ZeroCouponYieldCurveDataModel::ZeroCouponYieldCurveDataModel(QObject *parent) : QAbstractTableModel(parent)
{
	setupMQSession();
}

void ZeroCouponYieldCurveDataModel::setupMQSession()
{
	auto settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
	_session = MessageService::getInstance().createSession(Session::AUTO_ACKNOWLEDGE);
	_destinationC2S.reset(_session->createQueue(settings->value("MessageService/client_side_demand").toString().toStdString()));
	_destinationS2C.reset(_session->createTopic(settings->value("MessageService/server_side_publish").toString().toStdString()));
	_consumer.reset(_session->createConsumer(_destinationS2C.get(), "Group=4"));
	_producer.reset(_session->createProducer(_destinationC2S.get()));
	_producer->setDeliveryMode(DeliveryMode::PERSISTENT);
}

void ZeroCouponYieldCurveDataModel::onMessage(Message const* message_)
{
	MapMessage const* mapMessage = dynamic_cast<MapMessage const*>(message_);
	MessageType type = (MessageType)mapMessage->getByteProperty("Type");
	switch (type)
	{
	case PUBLISH_YIELD_CURVE:
		onDataGet(parseMessage(mapMessage));
		break;
	default:
		break;
	}
}

bool ZeroCouponYieldCurveDataModel::initializeData()
{
	beginResetModel();
	yieldcurveClasses.clear();
	curveName2IdMap.clear();

	unique_ptr<MapMessage> message(_session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::SETTING);
	message->setByteProperty("Type", QUERY_ALL_YIELDCURVES);
	unique_ptr<TemporaryQueue> tmpQueue(_session->createTemporaryQueue());
	unique_ptr<MessageConsumer> tmpConsumer(_session->createConsumer(tmpQueue.get()));
	auto listener = tmpConsumer->getMessageListener();
	message->setCMSReplyTo(tmpQueue.get());
	_producer->send(message.get());
	string messageId = message->getCMSMessageID();

	//QMessageBox messageBox;
	//messageBox.setText("Initializing Yieldcurve...");
	//messageBox.setWindowTitle("Initializing");
	//messageBox.setStandardButtons(QMessageBox::Cancel);
	//messageBox.show();
	//auto stopWaiting = [&tmpConsumer, &messageBox](QAbstractButton* button)
	//{
	//	if (messageBox.buttonRole(button) == QMessageBox::RejectRole)
	//		tmpConsumer->close();
	//};
	//connect(&messageBox, &QMessageBox::buttonClicked, stopWaiting);

	bool isLast = false;
	try
	{
		while (true)
		{
			unique_ptr<MapMessage> message = unique_ptr<MapMessage>(dynamic_cast<MapMessage*>(tmpConsumer->receiveNoWait()));
			if (message)
			{
				isLast = message->getBoolean("IsLast");
				if (isLast)
					break;
				onDataGet(parseMessage(message.get()));
			}
			QCoreApplication::processEvents();
		}
	}
	catch (cms::IllegalStateException const& e)
	{
		if (getCurvesNum() == 0)
		{
			addYieldCurve();
		}
		return false;
	}
	if (isLast)
	{
		endResetModel();
		_consumer->setMessageListener(this);

		ZeroCouponYieldCurveListModel::getInstance().initializeData();

		//不加这个会出问题
		if (getCurvesNum() == 0)
		{
			addYieldCurve();
		}

		return true;
	}
	else
	{
		endResetModel();
		if (getCurvesNum() == 0)
		{
			addYieldCurve();
		}
		return false;
	}
}

YieldCurveSimplifyClass ZeroCouponYieldCurveDataModel::parseMessage(cms::MapMessage const* mapMessage_)
{
	YieldCurveSimplifyClass yieldcurveclass;
	yieldcurveclass.yieldcurveId = mapMessage_->getInt("yieldcurveid");
	yieldcurveclass.yieldCurveName = mapMessage_->getString("yieldcurvename");
	yieldcurveclass.isAvailable = mapMessage_->getBoolean("isavailable");
	int pointsnum = mapMessage_->getInt("yieldcurvepointsnum");
	YieldCurve points;
	splitBytes2Points(mapMessage_->getBytes("yieldcurvedata"), points, pointsnum);
	yieldcurveclass.yieldcurve = points;
	assert(points.size() == pointsnum);
	return yieldcurveclass;
}

void ZeroCouponYieldCurveDataModel::onDataGet(YieldCurveSimplifyClass const& data_)
{
	QString dataname = QString::fromStdString(data_.yieldCurveName);
	auto& listIns = ZeroCouponYieldCurveListModel::getInstance();
	listIns.doBeginResetModel();
	beginResetModel();
	if (curveName2IdMap.contains(dataname))
	{
		int rowIndex = curveName2IdMap[dataname];
		if(rowIndex==displayCurveNum && (_editFlag==true || _addFlag==true))
		{
			_oldOne = data_;
		}
		else
		{
			yieldcurveClasses[rowIndex] = data_;
		}
		curveId2VectorIndexMap[data_.yieldcurveId] = rowIndex;
	}
	else
	{
		int lastRow = getCurvesNum();
		yieldcurveClasses.push_back(data_);
		curveName2IdMap[dataname] = lastRow;
		curveId2VectorIndexMap[data_.yieldcurveId] = lastRow;
	}
	listIns.doEndResetModel();
	endResetModel();
}

YieldCurveSimplifyClass* ZeroCouponYieldCurveDataModel::getYieldCurveById(int id)
{
	if (curveId2VectorIndexMap.contains(id))
	{
		return &yieldcurveClasses[curveId2VectorIndexMap[id]];
	}
	else
	{
		return nullptr;
	}
}

int ZeroCouponYieldCurveDataModel::columnCount(const QModelIndex& index) const
{
	return (int)ZeroCouponYieldCurveTableColumnHeader::END_OF_COLUMN;
}

int ZeroCouponYieldCurveDataModel::rowCount(const QModelIndex& index) const
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (ins.getCurvesNum() <= 0)
	{
		return 0;
	}
	if (ins.isValidDisplayNum())
	{
		return ins.yieldcurveClasses[displayCurveNum].getPointsNum();
	}
	else
	{
		return 0;
	}
}

void YieldCurveSimplifyClass::setPoint(int dayT, double rate)
{
	for (auto& point : yieldcurve)
	{
		if (point.dayT == dayT)
		{
			point.rate = rate;
			return;
		}
	}
	if (getPointsNum() < MAX_YIELD_CURVE_POINTS_NUM)
	{
		yieldcurve.push_back({ dayT, rate });
		return;
	}
}

double YieldCurveSimplifyClass::getR(int dayT)
{
	if (getPointsNum() == 0)
	{
		return ZeroCouponYieldCurveDataModel::getInstance().DEFAULT_RATE;
	}

	int t0 = yieldcurve[0].dayT;
	double r0 = yieldcurve[0].rate;

	if (dayT <= t0)
	{
		return r0;
	}

	for (int i = 1; i < getPointsNum(); ++i)
	{
		if (yieldcurve[i].dayT < dayT)
		{
			t0 = yieldcurve[i].dayT;
			r0 = yieldcurve[i].rate;
		}
		else
		{
			int t1 = yieldcurve[i].dayT;
			double r1 = yieldcurve[i].rate;
			return (r0 * (t1 - dayT) + r1 * (dayT - t0)) / (t1 - t0);
		}
	}

	return r0;
}

Qt::ItemFlags ZeroCouponYieldCurveDataModel::flags(const QModelIndex& index) const
{
	auto column = (ZeroCouponYieldCurveTableColumnHeader)index.column();
	if (column == ZeroCouponYieldCurveTableColumnHeader::DAYT || column == ZeroCouponYieldCurveTableColumnHeader::RATE)
	{
		return QAbstractTableModel::flags(index) | Qt::ItemFlag::ItemIsEditable;
	}
	else
	{
		return QAbstractTableModel::flags(index);
	}
}

QVariant ZeroCouponYieldCurveDataModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
	{
		return QVariant();
	}

	if (role == Qt::TextAlignmentRole)
	{
		return QVariant(Qt::AlignHCenter | Qt::AlignVCenter);
	}
	else if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
		return ins.getData(index.row(), (ZeroCouponYieldCurveTableColumnHeader)index.column());
	}
	return QVariant();
}

QVariant ZeroCouponYieldCurveDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (role == Qt::TextAlignmentRole)
	{
		return QVariant(Qt::AlignHCenter | Qt::AlignVCenter);
	}
	else if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		if (orientation == Qt::Horizontal)
		{
			auto col = ZeroCouponYieldCurveTableColumnHeader(section);
			return headerText[col];
		}
		else if (orientation == Qt::Vertical)
		{
			return section + 1;
		}
	}
	return QVariant();
}

QVariant ZeroCouponYieldCurveDataModel::getData(int row, ZeroCouponYieldCurveTableColumnHeader col)
{
	if (!isValidDisplayNum())
	{
		return QVariant();
	}
	auto& yieldcurve = yieldcurveClasses[displayCurveNum];
	auto& rowdata = yieldcurve.yieldcurve[row];
	if (col == ZeroCouponYieldCurveTableColumnHeader::RATE)
	{
		return QString::number(rowdata.rate, 'f', 4);
	}
	else if (col == ZeroCouponYieldCurveTableColumnHeader::DAYT)
	{
		return rowdata.dayT;
	}
	else if (col == ZeroCouponYieldCurveTableColumnHeader::CONDITION)
	{
		if (yieldcurve.isAvailable == true)
		{
			return "Available";
		}
		else
		{
			return "Deleted";
		}
	}
	else if (col == ZeroCouponYieldCurveTableColumnHeader::ID)
	{
		return yieldcurve.yieldcurveId;
	}
	return QVariant();
}

vector<unsigned char> ZeroCouponYieldCurveDataModel::points2ByteArray(YieldCurve const& yieldcurve_)
{
	auto sizeT = sizeof(YieldCurvePoint);
	int nTs = yieldcurve_.size();
	std::vector<unsigned char> arrayOfBytes(sizeT * nTs);
	for (int i = 0; i< nTs; ++i)
	{
		const YieldCurvePoint& value = yieldcurve_[i];
		for (int j = 0; j < sizeT; j++)
		{
			memcpy(&arrayOfBytes[sizeT * i], &value, sizeT);
		}
	}
	return arrayOfBytes;
}

void ZeroCouponYieldCurveDataModel::splitBytes2Points(vector<unsigned char> const& source_, YieldCurve& target_, int pointsnum)
{
	auto sizeT = sizeof(YieldCurvePoint);
	assert(source_.size() % sizeT == 0);
	int datasize = source_.size() / sizeT;
	int nTs = pointsnum < datasize ? pointsnum : datasize;
	for (int i = 0; i < nTs; ++i)
	{
		YieldCurvePoint value;
		memcpy(&value, &source_[i * sizeT], sizeT);
		target_.push_back(value);
	}
}

bool ZeroCouponYieldCurveDataModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::EditRole)
	{
		//auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
		if (!isValidDisplayNum())
		{
			return false;
		}
		if (value.toString() == "")
		{
			return false;
		}
		auto column = (ZeroCouponYieldCurveTableColumnHeader)index.column();
		auto &curveData = yieldcurveClasses[displayCurveNum];
		auto &rowData = curveData.yieldcurve[index.row()];
		beginResetModel();
		switch (column)
		{
		case ZeroCouponYieldCurveTableColumnHeader::DAYT:
			if (_editFlag == false)
			{
				_oldOne = curveData;
				_editFlag = true;
				_changenum = displayCurveNum;
			}
			deleteRatePoint(index.row());
			curveData.setPoint(value.toInt(), rowData.rate);
			break;
		case ZeroCouponYieldCurveTableColumnHeader::RATE:
			if (_editFlag == false)
			{
				_oldOne = curveData;
				_editFlag = true;
				_changenum = displayCurveNum;
			}
			rowData.rate = value.toDouble();
			break;
		default:
			break;
		}
		curveData.selfsort();
		endResetModel();
		_parentDialog->refreshLine();
		return true;
	}
	return false;
}

bool ZeroCouponYieldCurveDataModel::toMapMessageOfYieldCurve(YieldCurveSimplifyClass & curveData, std::unique_ptr<cms::MapMessage> &message_)
{
	if (!message_)
	{
		return false;
	}
	
	message_->setInt("yieldcurveid", curveData.yieldcurveId);
	message_->setString("yieldcurvename", curveData.yieldCurveName);
	message_->setBoolean("isavailable", curveData.isAvailable);
	message_->setInt("yieldcurvepointsnum", curveData.getPointsNum());
	message_->setBytes("yieldcurvedata", points2ByteArray(curveData.yieldcurve));
	return true;
}

void ZeroCouponYieldCurveDataModel::addRatePoint()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (!ins.isValidDisplayNum())
	{
		return;
	}
	auto& curveData = ins.yieldcurveClasses[ins.displayCurveNum];
	if (ins._editFlag == false)
	{
		ins._oldOne = curveData;
		ins._editFlag = true;
		ins._changenum = ins.displayCurveNum;
	}
	if (curveData.getPointsNum() < MAX_YIELD_CURVE_POINTS_NUM - 1)
	{
		ins.beginResetModel();//lazy way to refresh
		curveData.setPoint(-1, ins.DEFAULT_RATE);
		curveData.selfsort();
		ins.endResetModel();
	}
}

void ZeroCouponYieldCurveDataModel::deleteRatePoint(int row)
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (!ins.isValidDisplayNum())
	{
		return;
	}
	auto& curveData = ins.yieldcurveClasses[ins.displayCurveNum];
	if (ins._editFlag == false)
	{
		ins._oldOne = curveData;
		ins._editFlag = true;
		ins._changenum = ins.displayCurveNum;
	}
	ins.beginResetModel();
	curveData.yieldcurve.erase(curveData.yieldcurve.begin() + row);
	curveData.selfsort();
	ins.endResetModel();
}

void ZeroCouponYieldCurveDataModel::changeConditionOfYieldCurve()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (!ins.isValidDisplayNum())
	{
		return;
	}
	auto& curveData = ins.yieldcurveClasses[ins.displayCurveNum];
	if (ins._editFlag == false)
	{
		ins._oldOne = curveData;
		ins._editFlag = true;
		ins._changenum = ins.displayCurveNum;
	}
	ins.beginResetModel();
	curveData.isAvailable = !curveData.isAvailable;
	ins.endResetModel();
}

bool ZeroCouponYieldCurveDataModel::addYieldCurve()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (ins.getCurvesNum() >= MAX_YIELD_CURVE_NUM)
	{
		return false;
	}
	auto& listIns = ZeroCouponYieldCurveListModel::getInstance();
	if (ins._addFlag == true)
	{
		auto reply = QMessageBox::question(0, "Added yield curve unsaved", "Apply unsaved new yield curve?");
		if (reply == QMessageBox::Yes)
		{
			ins.applyChange();
		}
		else
		{
			ins.revertChange();
		}
	}
	else if (ins._editFlag == true)
	{
		auto reply = QMessageBox::question(0, "Change of yield curve unsaved", "Apply unsaved change of yield curve?");
		if (reply == QMessageBox::Yes)
		{
			ins.applyChange();
		}
		else
		{
			ins.revertChange();
		}
	}
	auto newCurveData = YieldCurveSimplifyClass();

	//采用曲线命名唯一方式之后需要检查新生成曲线名
	//自动重命名
	QString oldname = QString::fromStdString(newCurveData.yieldCurveName);
	if (ins.curveName2IdMap.contains(oldname))
	{
		int i = 1;
		while(true)
		{
			QString newname = oldname + "(" + QString::number(i) +")";
			if (ins.curveName2IdMap.contains(newname))
			{
				++i;
				continue;
			}
			else
			{
				newCurveData.yieldCurveName = newname.toStdString();
				break;
			}
		}
	}
	ins._addFlag = true;
	ins.beginResetModel();
	listIns.doBeginResetModel();
	ins.doInsertYieldCurve(newCurveData);
	ins.displayCurveNum = ins.getCurvesNum() - 1;
	ins._changenum = ins.displayCurveNum;
	ins.curveName2IdMap[QString::fromStdString(newCurveData.yieldCurveName)] = ins.displayCurveNum;
	ins.addRatePoint();//免费赠送一个点，可以不送
	ins._editFlag = false;//默认曲线不置true
	ins._oldOne = ins.yieldcurveClasses[ins.displayCurveNum];
	listIns.doEndResetModel();
	ins.endResetModel();
	return true;
}

void ZeroCouponYieldCurveDataModel::applyChange()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (!ins.isValidDisplayNum())
	{
		return;
	}
	auto& curveData = ins.yieldcurveClasses[ins.displayCurveNum];
	unique_ptr<MapMessage> message(ins._session->createMapMessage());
	message->setByteProperty("Group", (unsigned char)MessageGroup::SETTING);
	if (ins._addFlag == true)
	{
		message->setByteProperty("Type", ADD_YIELDCURVE);
	}
	else
	{
		message->setByteProperty("Type", UPDATE_YIELDCURVE);
	}
	ins.toMapMessageOfYieldCurve(curveData, message);
	ins._producer->send(message.get());
	ins._addFlag = false;
	ins._editFlag = false;
}

void ZeroCouponYieldCurveDataModel::revertChange()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	auto& listIns = ZeroCouponYieldCurveListModel::getInstance();
	auto& curveData = ins.yieldcurveClasses[ins.displayCurveNum];
	listIns.doBeginResetModel();
	ins.beginResetModel();
	if (ins._addFlag == true)//理论上这时候显示的也应该是vector最后一个元素
	{
		if (ins.getCurvesNum() <= 1)//如果只剩一条曲线，不删除，恢复到初始态
		{
			curveData = ins._oldOne;
		}
		else
		{
			ins.displayCurveNum = ins.getCurvesNum() - 2;
			QString deletename = QString::fromStdString(ins.yieldcurveClasses[ins._changenum].yieldCurveName);
			ins.curveName2IdMap.remove(deletename);
			ins.yieldcurveClasses.erase(ins.yieldcurveClasses.end() - 1);
			ins._addFlag = false;
		}
	}
	else if (ins._editFlag == true)
	{
		curveData = ins._oldOne;
	}
	ins._editFlag = false;
	ins.endResetModel();
	listIns.doEndResetModel();
}

int ZeroCouponYieldCurveListModel::rowCount(const QModelIndex &parent) const
{
	return ZeroCouponYieldCurveDataModel::getInstance().getCurvesNum();
}

QVariant ZeroCouponYieldCurveListModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
	{
		return QVariant();
	}

	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	if (index.row() < 0 || index.row() >= ins.getCurvesNum())
	{
		return QVariant();
	}
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		return QString::fromStdString(ins.getCurveName(index.row()));
	}
	return QVariant();
}

void ZeroCouponYieldCurveListModel::cutQString(QString &string, unsigned int length)
{
	QByteArray bytes = string.toUtf8();
	bytes.truncate(length);
	string = QString(bytes);
}

bool ZeroCouponYieldCurveListModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::EditRole)
	{
		QString actuallyName = value.toString();
		if (actuallyName == "")
		{
			return false;
		}
		cutQString(actuallyName, CHAR_SMALL_SIZE - 2);
		auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
		int row = ins.displayCurveNum;
		QString oldname = QString::fromStdString(ins.yieldcurveClasses[row].yieldCurveName);
		if (oldname == actuallyName)
		{
			return true;
		}
		if (ins.curveName2IdMap.contains(actuallyName))
		{
			int i = 1;
			while (true)
			{
				QString proname = "(" + QString::number(i) + ")";
				cutQString(actuallyName, CHAR_SMALL_SIZE - proname.length() - 1);
				QString newname = actuallyName + proname;
				if (oldname == newname)
				{
					return true;
				}
				if (ins.curveName2IdMap.contains(newname))
				{
					continue;
				}
				else
				{
					actuallyName = newname;
					break;
				}
				++i;
			}
		}
		ins.setCurveName(row, actuallyName);
		return true;
	}
	return false;
}

void ZeroCouponYieldCurveDataModel::setCurveName(int row_, QString name_)
{
	if (yieldcurveClasses[row_].yieldcurveId == -1)
	{
		if (_changenum == row_ && (_addFlag == true || _editFlag == true))
		{
			QString oldname = QString::fromStdString(yieldcurveClasses[row_].yieldCurveName);
			auto it = curveName2IdMap.find(oldname);
			if (it == curveName2IdMap.end())
			{
				QMessageBox::warning(0, "WRONG", "这条曲线的旧名字没加入map");
				return;
			}
			_oldOne.yieldCurveName = name_.toStdString();
			yieldcurveClasses[row_].yieldCurveName = name_.toStdString();
			curveName2IdMap.erase(it);
			curveName2IdMap[name_] = row_;
			_editFlag = true;
		}
		else
		{
			QMessageBox::warning(0, "WRONG", "id为-1说明是新加曲线，但是记录的正在编辑曲线不是现在这个");
		}
	}
	else
	{
		QString oldname = QString::fromStdString(yieldcurveClasses[row_].yieldCurveName);
		auto it = curveName2IdMap.find(oldname);
		if (it == curveName2IdMap.end())
		{
			QMessageBox::warning(0, "WRONG", "这条曲线的旧名字没加入map");
			return;
		}
		yieldcurveClasses[row_].yieldCurveName = name_.toStdString();
		curveName2IdMap.erase(it);
		curveName2IdMap[name_] = row_;

		//发给服务器端
		unique_ptr<MapMessage> message(_session->createMapMessage());
		message->setByteProperty("Group", (unsigned char)MessageGroup::SETTING);
		message->setByteProperty("Type", CHANGE_NAME_YIELDCURVE);
		auto& curveData = yieldcurveClasses[row_];
		message->setInt("yieldcurveid", yieldcurveClasses[row_].yieldcurveId);
		message->setString("yieldcurvename", yieldcurveClasses[row_].yieldCurveName);
		_producer->send(message.get());
	}
}

Qt::ItemFlags ZeroCouponYieldCurveListModel::flags(const QModelIndex &index) const
{
	return QAbstractListModel::flags(index) | Qt::ItemFlag::ItemIsEditable;
}

bool ZeroCouponYieldCurveListModel::initializeData()
{
	return true;
}

void ZeroCouponYieldCurveDataModel::renewDisplayCurve(int row)
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	ins.beginResetModel();
	if (_addFlag == true && row!=ins._changenum)
	{
		auto reply = QMessageBox::question(0, "Added yield curve unsaved", "Apply unsaved new yield curve?");
		if (reply == QMessageBox::Yes)
		{
			ins.applyChange();
		}
		else
		{
			ins.revertChange();
		}
	}
	else if (_editFlag == true && row!=ins._changenum)
	{
		auto reply = QMessageBox::question(0, "Change of yield curve unsaved", "Apply unsaved change of yield curve?");
		if (reply == QMessageBox::Yes)
		{
			ins.applyChange();
		}
		else
		{
			ins.revertChange();
		}
	}
	ins.displayCurveNum = row;
	ins.endResetModel();
}

bool ZeroCouponYieldCurveDataModel::isValidDisplayNum()
{
	if (displayCurveNum >= getCurvesNum() || displayCurveNum < 0)
	{
		return false;
	}
	else
	{
		return true;
	}
}