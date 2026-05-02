#pragma once
#include "VolatilityCurve.h"
#include <QString>

enum class CombineCurveParameter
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
	FREQ,
	MA,
	SPOT_CALC_METHOD,
	BASE_CHOICE,
	RECENT_BOS,
	MA_BOS,

	COLUMN_NUMBER,
};

class CombineCurve :public VolatilityCurve
{
	friend class CombinePlot;
public:
	CombineCurve() = default;
	virtual ~CombineCurve() = default;
	
	double getY(double X, CallPut callPut_ = CallPut::CALL) const override;
	QString getParameters() const override;
	void setParameters(QString paramStr_) override;
	void setFittingParameter(CombineCurveParameter key, double value);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
	double _vc = 0;
	double _sc = 0;
	double _cc = 0;
	double _pc = 0;
	double _dc = 0;
	double _uc = 0;
	double _dsm = 0;
	double _usm = 0;
	double _kdown = 0;
	double _kup = 0;
	int _freq = 0;
	int _ma = 0;
	int _spotCalculationMethod = 0;
	int _baseChoice = 0;
	double _recentBOS = 0.0;
	double _MABOS = 0.0;
};