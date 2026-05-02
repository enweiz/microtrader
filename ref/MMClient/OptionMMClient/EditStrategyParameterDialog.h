#pragma once

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QList>
#include <QCheckBox>
#include <QPushButton>
#include <QSet>
#include <QTabWidget>

#include "StrategyDataModel.h"
#include "ui_EditStrategyParameterDialog.h"

class EditStrategyParameterDialogBase : public QDialog
{
	Q_OBJECT

public:
	EditStrategyParameterDialogBase(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent = Q_NULLPTR)
		: QDialog(parent), _pStrategy(pStrategy_) {}
	virtual void setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_) = 0;
	virtual void setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_, bool enforceRefresh_) = 0;
	virtual QString getData() const = 0;
	virtual void setEditMode(bool flag) = 0;

protected:
	std::shared_ptr<StrategyData> _pStrategy;
	bool _editMode = false;
};

class EditStrategyParameterDialog : public EditStrategyParameterDialogBase
{
	Q_OBJECT

public:
	EditStrategyParameterDialog(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent = Q_NULLPTR);
	void setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_);
	void setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_, bool enforceRefresh_)
	{
		return setData(params_, type_, paramNames_);
	}
	QString getData() const;
	void setEditMode(bool flag) { _editMode |= flag; }

	void accept() override;
	void reject() override;

private:
	Ui::EditStrategyParameterDialog ui;
	QVBoxLayout* _verticalLayout = Q_NULLPTR;
	QTabWidget* _paraTabs = Q_NULLPTR;
	QDialogButtonBox* _buttonBox = Q_NULLPTR;
	QList<QLineEdit*> _edits;
	QList<QLineEdit*> _danglingEdits;
	QList<QCheckBox*> _checkboxes;
	QSet<int> _quickParameterIndices;
	
	bool initFlag = false;
};