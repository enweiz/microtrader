#include "SetCurveDialog.h"
#include "VolatilityManagerModel.h"

SetCurveDialog::SetCurveDialog(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QWidget *parent)
	: QDialog(parent), _exchangeId(exchangeId_), _underlyingId(underlyingId_), _expiryDate(expiryDate_)
{
	ui.setupUi(this);
	initialize();
}

SetCurveDialog::~SetCurveDialog()
{
}

void SetCurveDialog::initialize()
{
	auto curves = VolatilityManagerModel::getInstance().getAllCurvesForExpiry(_exchangeId, _underlyingId, _expiryDate);
	ui.curveComboBox->setEditable(false);
	int currentIndex = 0;
	int count = 0;
	for (auto curve : curves)
	{
		ui.curveComboBox->addItem(curve->curveName);
		if (curve->isApplied)
			currentIndex = count;
		++count;
	}
	ui.curveComboBox->setCurrentIndex(currentIndex);
	connect(ui.buttonBox, &QDialogButtonBox::accepted, this, &SetCurveDialog::accept);
	connect(ui.buttonBox, &QDialogButtonBox::rejected, this, &SetCurveDialog::reject);
}

void SetCurveDialog::accept()
{
	VolatilityManagerModel::getInstance().setCurve(_exchangeId, _underlyingId, _expiryDate, ui.curveComboBox->currentText());
	QDialog::accept();
}
