#pragma once
#include "DataTypes.h"

#include <QAbstractTableModel>
#include <cms/MapMessage.h>
#include <QHash>
#include <memory>

struct VolatilityCurve : public QAbstractTableModel
{
	Q_OBJECT

public:
	static QHash<QString, double> parseParameterString(QString paramStr_);
	virtual ~VolatilityCurve() = default;

	ExchangeId exchangeId;
	QString underlyingId;
	QDate expiryDate;
	QString curveName;
	bool isApplied;
	bool isAutoFitCurve;
	bool isAutoFitOffset;
	bool refitRequested;
	bool isFutureReferenceFixed;
	CurveTypeId curveTypeId;
	double minSpot;
	double maxSpot;
	double minSigma;
	double maxSigma;
	double futureReference;

	virtual QString getParameters() const { return QString(); }

	virtual void setParameters(QString paramStr_) {}
	virtual double getY(double x, CallPut callPut_ = CallPut::CALL) const { return 0; }

	int rowCount(const QModelIndex &parent = QModelIndex()) const override { return 0; }
	int columnCount(const QModelIndex &parent = QModelIndex()) const override { return 0; }
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override { return QVariant(); }
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const { return QVariant(); }
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) { return false; }

	virtual bool getFitCondition() { return false; }

	//  [9/16/2020 liujl5]
	virtual QString getParametersBackUp() const { return old_parameters; }
	virtual void setParametersBackUp(const QString& paramStr_) {
		old_parameters = paramStr_;
	}
	virtual double getYBackUp(double x, CallPut callPut_ = CallPut::CALL) const { return 0; }
	double old_futureReference;
	QString old_parameters;

signals:
	void autoFitCurveChanged(bool);
	void autoFitOffsetChanged(bool);
	void refitRequestedChanged(bool);
	void futureReferenceFixedChanged(bool);
	void minSpotChanged(double);
	void maxSpotChanged(double);
	void minSigmaChanged(double);
	void maxSigmaChanged(double);
	void futureReferenceChanged(double);

public slots:
	virtual void onAutoFitCurveChange(bool);
	void onAutoFitOffsetChange(bool);
	void onRefitRequestedChange(bool);
	void onFutureReferenceFixedChange(bool);
	void onMinSpotChange(double);
	void onMaxSpotChange(double);
	void onMinSigmaChange(double);
	void onMaxSigmaChange(double);
	virtual void onFutureReferenceChange(double);
};