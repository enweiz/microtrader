#pragma once

#include <QWidget>
#include <QComboBox>
#include <QLabel>
#include <QCheckBox>
#include <QPushButton>
#include <QToolButton>
#include <QTableView>
#include <QWheelEvent>
#include <memory>
#include <QAction>
//#include "ui_VolatilityManagerPlus.h"
#include "VolatilityManagerModel.h"
#include "VolatilitySurfaceWidget.h"

class VolatilityManagerPlus : public QWidget
{
	Q_OBJECT

public:
	VolatilityManagerPlus(QWidget *parent = Q_NULLPTR);
	virtual ~VolatilityManagerPlus() = default;

	void initialize();
	QString getUnderlying();
	void setUnderlying(QString underlying_);
	void closeEvent(QCloseEvent *event) override;

	bool isShowBackup();
	void setShowBackup(bool bShow);
protected:
	void createActionPushButton();
	//Ui::VolatilityManagerPlus ui;
	VolatilitySurfaceWidget* _currentSurfaceWidget = Q_NULLPTR;
	std::shared_ptr<QVBoxLayout> _verticalLayout;
	std::shared_ptr<QHBoxLayout> _horizontalLayout;
	std::shared_ptr<QLabel> _exchangeLabel;
	std::shared_ptr<QComboBox> _exchangeComboBox;
	std::shared_ptr<QLabel> _underlyingLabel;
	std::shared_ptr<QComboBox> _underlyingComboBox;
	QPushButton *_rescaleAllPushButton = Q_NULLPTR;
	QToolButton *_parameterDisplayPushButton = Q_NULLPTR;
	QPushButton *_globalEditPushButton = Q_NULLPTR;
	QPushButton *_globalSavePushButton = Q_NULLPTR;
	QPushButton *_globalDiscardPushButton = Q_NULLPTR;
	QPushButton *_actionButton = Q_NULLPTR;

	//  [9/16/2020 liujl5] 
	QAction* _onlyContinuousAction = Q_NULLPTR;
	QAction* _showBackupCurveAction = Q_NULLPTR;
private slots:
	void onUnderlyingChange(QString const& currentUnderlying_);
	void onParameterDisplay(bool isChecked_);
	void onOnlyContinuous(bool checked = false);
	void onResetUnderlyings(QString const& exchangeStr_);

};
