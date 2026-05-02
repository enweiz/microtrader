#pragma once
#include "WingModelCurve.h"

enum class EnhancedWingCurveVCSCParameter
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
	RelativeVCChangeLimit,
	RelativeSCChangeLimit,
	COUNT,
};

enum class VerticalManualChangeParameter
{
	CCManual,
	PCManual,
	KUPManual,
	KDOWNManual,
	COUNT,
};

class EnhancedWingCurveVCSC :public WingModelCurve
{
	Q_OBJECT

	friend class EnhancedWingCurveVCSCPLot;
public:
	EnhancedWingCurveVCSC();
	virtual ~EnhancedWingCurveVCSC() = default;

	QString getParameters() const override;
	void setParameters(QString paramStr_) override;
	void setFittingParameter(EnhancedWingCurveVCSCParameter key, double value);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	bool setManualAdaptionData(EnhancedWingCurveVCSCParameter key, const QVariant &value);

	virtual bool getFitCondition() override { return _successFitFlag; }

protected:
	bool _successFitFlag = false;
	QColor _OKColor, _failColor;

private:
	struct FitData
	{
		double strike;
		double vega;
		double sigma;
	};

	double _relativeVCChangeLimit = 0;
	double _relativeSCChangeLimit = 0;

	void preAutoFit();
	QVector<FitData> getFitData();
	void fitCurve();
	void fitCCCurve(double x, double y);
	void fitPCCurve(double x, double y);
	void fitKupCurve(double x, double y);
	void fitKdownCurve(double x, double y);
	double getAi(double strike);
	double getBi(double strike);
	double getBiCC(double strike);
	double getCiCC(double strike);
	double getBiPC(double strike);
	double getCiPC(double strike);
	double getBiKup(double strike);
	double getCiKup(double strike);
	double getBiKdown(double strike);
	double getCiKdown(double strike);

public slots:
	void onAutoFitCurveChange(bool) override;
	void onFutureReferenceChange(double) override;
	void onRefreshFitAbnormalCondition(double);

signals:
	void successFitFlagChange(bool);
};