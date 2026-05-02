#pragma once
#include "EnhancedWingCurveVCSC.h"
#include <QStyledItemDelegate>

enum class RestrainedMarketImpliedCurveParameter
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
	BandWidth, 
	//  [7/20/2020 liujl5]
	IAF,
	FR,
	FCN,
	COUNT,
};


class RestrainedMarketImpliedCurveDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	RestrainedMarketImpliedCurveDelegate(QObject *parent);
	~RestrainedMarketImpliedCurveDelegate();

	QWidget* createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const;
	void setEditorData(QWidget *editor, const QModelIndex &index) const;
	void setModelData(QWidget *editor, QAbstractItemModel *model
		, const QModelIndex &index) const;
};

class RestrainedMarketImpliedCurve :public EnhancedWingCurveVCSC
{
	friend class RestrainedMarketImpliedCurvePLot;
public:
	RestrainedMarketImpliedCurve() = default;
	virtual ~RestrainedMarketImpliedCurve() = default;

	QString getParameters() const override;
	void setParameters(QString paramStr_) override;
	void setFittingParameter(RestrainedMarketImpliedCurveParameter key, double value);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);

	double getY(double strike_, CallPut callPut_ = CallPut::CALL) const override;
	double getLowerBound(double strike_, CallPut callPut_ = CallPut::CALL) const;
	double getUpperBound(double strike_, CallPut callPut_ = CallPut::CALL) const;

	QVector<double> getStrikes() const;

private:
	double _bandWidth = 0;

	bool     _iaf = false;
	double	 _fr  = 0;
	QString  _fcn;
};