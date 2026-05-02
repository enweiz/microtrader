#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QComboBox>
#include <QFormLayout>
#include <QStringList>
#include <QDialogButtonBox>
#include "ui_AddCurveDialog.h"

class AddCurveDialog : public QDialog, public Ui::AddCurveDialog
{
	Q_OBJECT

public:
	AddCurveDialog(QString exchange_, QString underlying_, QString expiryDate_, QWidget *parent = Q_NULLPTR);
	~AddCurveDialog();

	void createExchangeComboBox();
	void createUnderlyingComboBox();
	void createExpiryDateComboBox();
	void createCurveTypeComboBox();
	void createBottonBox();

	void createLineEdits();

	void createLayout();

private slots:
	void onExchangeChange(const QString &exchange_);
	void onUnderlyingChange(const QString &underlying_);
	void onDialogAccept();

private:

	QLineEdit* _nameLineEdit = Q_NULLPTR;
	QComboBox* _exchangeComboBox = Q_NULLPTR;
	QComboBox* _underlyingComboBox = Q_NULLPTR;
	QComboBox* _expiryDateComboBox = Q_NULLPTR;
	QComboBox* _curveTypeComboBox = Q_NULLPTR;
	QLineEdit* _minSpotLineEdit = Q_NULLPTR;
	QLineEdit* _maxSpotLineEdit = Q_NULLPTR;
	QLineEdit* _minSigmaLineEdit = Q_NULLPTR;
	QLineEdit* _maxSigmaLineEdit = Q_NULLPTR;
	QDialogButtonBox* _buttonBox = Q_NULLPTR;

	QFormLayout* _layout = Q_NULLPTR;

	QString _exchange;
	QString _underlying;
	QString _expiryDate;
};
