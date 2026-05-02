#pragma once
#include "VolatilityCurve.h"
enum class WingModelCurveParameter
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
};
class WingModelCurve :
	public VolatilityCurve
{
	friend class WingModelPlot;
public:
	WingModelCurve() = default;
	virtual ~WingModelCurve() = default;

	double getY(double x, CallPut callPut_ = CallPut::CALL) const override;
	QString getParameters() const override;
	void setParameters(QString paramStr_) override;
	virtual void setFittingParameter(WingModelCurveParameter key, double value);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	//  [9/16/2020 liujl5]
	void setParametersBackUp(const QString& paramStr_) override;
	double getYBackUp(double x, CallPut callPut_ = CallPut::CALL) const override;
protected:
	double _vc = 0;
	double _sc = 0;
	double _cc = 0;
	double _pc = 0;
	double _dc = 0;
	double _uc = 0;
	double _dsm = 0;
	double _usm  = 0;
	double _kdown = 0;
	double _kup = 0;


	double old_vc = 0;
	double old_sc = 0;
	double old_cc = 0;
	double old_pc = 0;
	double old_dc = 0;
	double old_uc = 0;
	double old_dsm = 0;
	double old_usm = 0;
	double old_kdown = 0;
	double old_kup = 0;
};

