#pragma once

#include <QAbstractTableModel>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>
#include <memory>
#include <vector>
#include <string>
#include <algorithm>

#include <QMap>
#include <QString>

#include "DataTypes.h"

enum class ZeroCouponYieldCurveTableColumnHeader
{
	ID,
	RATE,
	DAYT,
	CONDITION,
	END_OF_COLUMN,
};

struct YieldCurvePoint
{
	int dayT;
	double rate;
};
typedef std::vector<YieldCurvePoint> YieldCurve;

class ZeroCouponYieldCurvesDialog;

class YieldCurveSimplifyClass
{
public:
	YieldCurveSimplifyClass() {}
	~YieldCurveSimplifyClass() {}

	int yieldcurveId = -1;
	std::string yieldCurveName = "default curve";
	YieldCurve yieldcurve;
	bool isAvailable = false;

	void setPoint(int dayT, double rate);
	double getR(int dayT);
	int getPointsNum() { return yieldcurve.size(); }
	void selfsort(){ std::sort(yieldcurve.begin(), yieldcurve.end(), YieldCurveSimplifyClass::CompareYieldCurvePoint); }
private:
	static bool CompareYieldCurvePoint(const YieldCurvePoint& a, const YieldCurvePoint& b) { return a.dayT < b.dayT; }
};

class ZeroCouponYieldCurveListModel : public QAbstractListModel
{
public:
	static ZeroCouponYieldCurveListModel& getInstance()
	{
		static ZeroCouponYieldCurveListModel instance;
		return instance;
	}
	virtual ~ZeroCouponYieldCurveListModel(){}

	int rowCount(const QModelIndex &parent) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();

	void doBeginResetModel() { beginResetModel(); }
	void doEndResetModel() { endResetModel(); }
private:
	void cutQString(QString &string, unsigned int length);
};

class ZeroCouponYieldCurveDataModel :public QAbstractTableModel, public cms::MessageListener
{
public:
	static ZeroCouponYieldCurveDataModel& getInstance()
	{
		static ZeroCouponYieldCurveDataModel instance;
		return instance;
	}
	virtual ~ZeroCouponYieldCurveDataModel() {}

	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	QVariant getData(int row, ZeroCouponYieldCurveTableColumnHeader col);
	
	bool initializeData();
	void setParentDialog(ZeroCouponYieldCurvesDialog *parentDialog_) { _parentDialog = parentDialog_; }

private:
	ZeroCouponYieldCurvesDialog *_parentDialog;
	ZeroCouponYieldCurveDataModel(QObject *parent = Q_NULLPTR);
	ZeroCouponYieldCurveDataModel(ZeroCouponYieldCurveDataModel&) = delete;
	ZeroCouponYieldCurveDataModel(ZeroCouponYieldCurveDataModel const&) = delete;
	ZeroCouponYieldCurveDataModel& operator=(ZeroCouponYieldCurveDataModel const&) = delete;
	
	void setupMQSession();
	void onMessage(cms::Message const*);
	YieldCurveSimplifyClass parseMessage(cms::MapMessage const*);

public:
	double DEFAULT_RATE = 0.03;
	QMap<QString, int> curveName2IdMap;
	QMap<int, int> curveId2VectorIndexMap;
	YieldCurveSimplifyClass* getYieldCurveById(int id);
	static void addRatePoint();
	static void deleteRatePoint(int row);
	static void changeConditionOfYieldCurve();
	static bool addYieldCurve();
	//static void refreshYieldCurves();
	static void applyChange();
	static void revertChange();
	void renewDisplayCurve(int row);
	void doInsertYieldCurve(YieldCurveSimplifyClass& newCurveData){ yieldcurveClasses.push_back(newCurveData); }

	int displayCurveNum = 0;
	std::vector<YieldCurveSimplifyClass> yieldcurveClasses;
	int getCurvesNum() { return yieldcurveClasses.size(); }
	void setCurveName(int row_, QString name_);
	std::string getCurveName(int row_) { return yieldcurveClasses[row_].yieldCurveName; }//这里不检查row指标合法性，由调用者检查
	void onDataGet(YieldCurveSimplifyClass const&);

private:
	static const QMap<ZeroCouponYieldCurveTableColumnHeader, QString> headerText;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	bool toMapMessageOfYieldCurve(YieldCurveSimplifyClass& yieldcurveclass_, std::unique_ptr<cms::MapMessage> &message_);
	
	bool _addFlag = false;//标记一下添加曲线的状态，这个可以和下面的flag合并的，不过貌似不合并也ok
	bool _editFlag = false;//标记一下编辑未保存的状态
	int _changenum = 0;
	YieldCurveSimplifyClass _oldOne;//保存前一个状态

	std::vector<unsigned char> points2ByteArray(YieldCurve const& yieldcurve_);
	void splitBytes2Points(std::vector<unsigned char> const& source_, YieldCurve& target_, int pointsnum);
	bool isValidDisplayNum();
};