#pragma once
#include "WingModelCurve.h"

enum class EnhancedWingCurveVCParameter
{
	VC,
	SC,
	CC,
	PC,
	DC,
	UC,
	DSM,
	USM,
	KDOWN,
	KUP,
	RelativeChangeLimit,
	COUNT,
};

class EnhancedWingCurveVC :public WingModelCurve
{
public:
	EnhancedWingCurveVC() = default;
	virtual ~EnhancedWingCurveVC() = default;

	QString getParameters() const override;
	void setParameters(QString paramStr_) override;
	void setFittingParameter(EnhancedWingCurveVCParameter key, double value);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);

private:
	double _relativeChangeLimit = 0;
};