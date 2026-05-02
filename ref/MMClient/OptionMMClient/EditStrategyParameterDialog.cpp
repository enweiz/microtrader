#include "EditStrategyParameterDialog.h"
#include "StrategyDataModel.h"
#include "DataTypes.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QValidator>

using namespace std;

EditStrategyParameterDialog::EditStrategyParameterDialog(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent)
	: EditStrategyParameterDialogBase(pStrategy_, parent)
{
	ui.setupUi(this);

	_verticalLayout = new QVBoxLayout();
	_paraTabs = new QTabWidget();
	_paraTabs->setTabPosition(QTabWidget::West);
	_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);
	_verticalLayout->addWidget(_paraTabs);
	_verticalLayout->addWidget(_buttonBox);
	setLayout(_verticalLayout);

	setWindowTitle("Parameter setting");

	connect(_buttonBox, &QDialogButtonBox::accepted, this, &EditStrategyParameterDialog::accept);
	connect(_buttonBox, &QDialogButtonBox::rejected, this, &EditStrategyParameterDialog::reject);
}

void EditStrategyParameterDialog::setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_)
{
	if (type_ == StrategyTypeId::QUOTING_SPREAD_ADJUST_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		auto validator = new QIntValidator(this);
		auto lineEdit = new QLineEdit(params_[0], this);
		_edits << lineEdit;
		lineEdit->setValidator(validator);
		_formLayout->addRow("Max Spread Threshold: ", lineEdit);
	}
	else if (type_ == StrategyTypeId::QUOTING_ADJUST_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold: ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << deltaFadeLowerBoundLineEdit;
			deltaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Lower Bound: ", deltaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << deltaFadeUpperBoundLineEdit;
			deltaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Upper Bound: ", deltaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxDeltaOffsetTickLineEdit = new QLineEdit(params_[3], this);
			_edits << maxDeltaOffsetTickLineEdit;
			maxDeltaOffsetTickLineEdit->setValidator(validator);
			_formLayout->addRow("Max Delta Offset: ", maxDeltaOffsetTickLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[4], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound: ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[5], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound: ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[6], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset: ", maxVegaOffsetLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Delta: ", edit);
		} 
		
		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega: ", edit);
		}

	}
	else if (type_ == StrategyTypeId::FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold: ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << deltaFadeLowerBoundLineEdit;
			deltaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Lower Bound: ", deltaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << deltaFadeUpperBoundLineEdit;
			deltaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Upper Bound: ", deltaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxDeltaOffsetTickLineEdit = new QLineEdit(params_[3], this);
			_edits << maxDeltaOffsetTickLineEdit;
			maxDeltaOffsetTickLineEdit->setValidator(validator);
			_formLayout->addRow("Max Delta Offset: ", maxDeltaOffsetTickLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[4], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound: ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[5], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound: ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[6], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset: ", maxVegaOffsetLineEdit);
		}

		QLineEdit *edit0;
		{
			auto validator = new QDoubleValidator(this);
			edit0 = new QLineEdit(params_[7], this);
			_edits << edit0;
			edit0->setValidator(validator);
			_formLayout->addRow("Target Delta: ", edit0);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega: ", edit);
		}

		QCheckBox* check;
		{
			check = new QCheckBox("Auto Hedge?", this);
			_checkboxes << check;
			bool convertSuccess;
			bool futureHedgeFlag = params_[13].toInt(&convertSuccess);
			if (!convertSuccess) futureHedgeFlag = false;
			check->setChecked(futureHedgeFlag);
			edit0->setEnabled(!check->isChecked());
			_formLayout->addRow(check);
		}

		QLineEdit *edit1, *edit2, *edit3, *edit4;

		{
			auto validator = new QIntValidator(this);
			edit1 = new QLineEdit(params_[9], this);
			_edits << edit1;
			edit1->setValidator(validator);
			edit1->setEnabled(check->isChecked());
			_formLayout->addRow("Max Hedge Ticks: ", edit1);
		}

		{
			auto validator = new QIntValidator(this);
			edit2 = new QLineEdit(params_[10], this);
			_edits << edit2;
			edit2->setValidator(validator);
			edit2->setEnabled(check->isChecked());
			_formLayout->addRow("Trend Detect Ticks: ", edit2);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit3 = new QLineEdit(params_[11], this);
			_edits << edit3;
			edit3->setValidator(validator);
			edit3->setEnabled(check->isChecked());
			_formLayout->addRow("Min Delta: ", edit3);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit4 = new QLineEdit(params_[12], this);
			_edits << edit4;
			edit4->setValidator(validator);
			edit4->setEnabled(check->isChecked());
			_formLayout->addRow("Max Delta: ", edit4);
		}

		connect(check, &QCheckBox::clicked, 
			[this, check, edit0, edit1, edit2, edit3, edit4]()
		{
			auto flagChecked = check->isChecked();
			edit0->setEnabled(!flagChecked);
			edit1->setEnabled(flagChecked);
			edit2->setEnabled(flagChecked);
			edit3->setEnabled(flagChecked);
			edit4->setEnabled(flagChecked);
		});
	}
	else if (type_ == StrategyTypeId::FUTURE_HEDGE_QUOTING_ADJUST_M_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold: ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << deltaFadeLowerBoundLineEdit;
			deltaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Lower Bound: ", deltaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << deltaFadeUpperBoundLineEdit;
			deltaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Upper Bound: ", deltaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxDeltaOffsetTickLineEdit = new QLineEdit(params_[3], this);
			_edits << maxDeltaOffsetTickLineEdit;
			maxDeltaOffsetTickLineEdit->setValidator(validator);
			_formLayout->addRow("Max Delta Offset: ", maxDeltaOffsetTickLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[4], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound: ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[5], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound: ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[6], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset: ", maxVegaOffsetLineEdit);
		}

		QLineEdit *edit0;
		{
			auto validator = new QDoubleValidator(this);
			edit0 = new QLineEdit(params_[7], this);
			_edits << edit0;
			edit0->setValidator(validator);
			_formLayout->addRow("Target Delta: ", edit0);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega: ", edit);
		}

		QCheckBox* check;
		{
			check = new QCheckBox("Auto Hedge?", this);
			_checkboxes << check;
			bool convertSuccess;
			bool futureHedgeFlag = params_[12].toInt(&convertSuccess);
			if (!convertSuccess) futureHedgeFlag = false;
			check->setChecked(futureHedgeFlag);
			edit0->setEnabled(!check->isChecked());
			_formLayout->addRow(check);
		}

		QLineEdit *edit1, *edit2, *edit3, *edit4;

		{
			auto validator = new QIntValidator(this);
			edit1 = new QLineEdit(params_[9], this);
			_edits << edit1;
			edit1->setValidator(validator);
			edit1->setEnabled(check->isChecked());
			_formLayout->addRow("Max Hedge Ticks: ", edit1);
		}

		//{
		//	auto validator = new QIntValidator(this);
		//	edit2 = new QLineEdit(params_[10], this);
		//	_edits << edit2;
		//	edit2->setValidator(validator);
		//	edit2->setEnabled(check->isChecked());
		//	_formLayout->addRow("Trend Detect Ticks: ", edit2);
		//}

		{
			auto validator = new QDoubleValidator(this);
			edit3 = new QLineEdit(params_[10], this);
			_edits << edit3;
			edit3->setValidator(validator);
			edit3->setEnabled(check->isChecked());
			_formLayout->addRow("Min Delta: ", edit3);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit4 = new QLineEdit(params_[11], this);
			_edits << edit4;
			edit4->setValidator(validator);
			edit4->setEnabled(check->isChecked());
			_formLayout->addRow("Max Delta: ", edit4);
		}

		connect(check, &QCheckBox::clicked,
			[this, check, edit0, edit1, edit2, edit3, edit4]()
		{
			auto flagChecked = check->isChecked();
			edit0->setEnabled(!flagChecked);
			edit1->setEnabled(flagChecked);
			edit2->setEnabled(flagChecked);
			edit3->setEnabled(flagChecked);
			edit4->setEnabled(flagChecked);
		});
	}
	else if (type_ == StrategyTypeId::ENHANCED_FUTURE_HEDGE_QUOTING_ADJUST_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto label = new QLabel("Offset paras:", this);
			_formLayout->addRow(label);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold(快): ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound(快): ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound(快): ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[3], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset(快): ", maxVegaOffsetLineEdit);
		}

		QLineEdit *edit0;
		{
			auto validator = new QDoubleValidator(this);
			edit0 = new QLineEdit(params_[4], this);
			_edits << edit0;
			edit0->setValidator(validator);
			_formLayout->addRow("Target Delta(快): ", edit0);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[5], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega(快): ", edit);
		}

		{
			auto label = new QLabel("\nFader paras:", this);
			_formLayout->addRow(label);
		}

		QCheckBox *check2, *check3;
		{
			check2 = new QCheckBox("Fade Base Spread?", this);
			bool convertSuccess;
			bool baseFadeFlag = params_[21].toInt(&convertSuccess);
			if (!convertSuccess) baseFadeFlag = false;
			check2->setChecked(baseFadeFlag);
			_formLayout->addRow(check2);
		}
		{
			check3 = new QCheckBox("Fade Vol Spread?", this);
			bool convertSuccess;
			bool volFadeFlag = params_[22].toInt(&convertSuccess);
			if (!convertSuccess) volFadeFlag = false;
			check3->setChecked(volFadeFlag);
			_formLayout->addRow(check3);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[6], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Self Pos. Weight(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Parity Pos. Weight(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Neighbor Pos. Weight(快): ", edit);
		}

		{
			auto label = new QLabel("\nPanic mode paras:", this);
			_formLayout->addRow(label);
		}

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[9], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Time Window(ms)(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[10], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Single Panic Multiplier(快): ", edit);
		}

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[11], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Max Panic Times(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[12], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Delta Chg.(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[13], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Delta Ttl.(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[14], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Vega Chg.(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[15], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Vega Ttl.(快): ", edit);
		}

		{
			auto label = new QLabel("\nHedge paras:", this);
			_formLayout->addRow(label);
		}

		QCheckBox *check, *check1;
		{
			check = new QCheckBox("Auto Hedge?", this);
			bool convertSuccess;
			bool futureHedgeFlag = params_[19].toInt(&convertSuccess);
			if (!convertSuccess) futureHedgeFlag = false;
			check->setChecked(futureHedgeFlag);
			edit0->setEnabled(!check->isChecked());
			_formLayout->addRow(check);
		}

		{
			check1 = new QCheckBox("Hedge to Target?(快)", this);
			bool convertSuccess;
			bool targetHedgeFlag = params_[20].toInt(&convertSuccess);
			if (!convertSuccess) targetHedgeFlag = false;
			check1->setEnabled(check->isChecked());
			check1->setChecked(targetHedgeFlag);
			_formLayout->addRow(check1);
		}

		QLineEdit *edit1, *edit3, *edit4;

		{
			auto validator = new QIntValidator(this);
			edit1 = new QLineEdit(params_[16], this);
			_edits << edit1;
			edit1->setValidator(validator);
			edit1->setEnabled(check->isChecked());
			_formLayout->addRow("Max Hedge Ticks(快): ", edit1);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit3 = new QLineEdit(params_[17], this);
			_edits << edit3;
			edit3->setValidator(validator);
			edit3->setEnabled(check->isChecked());
			_formLayout->addRow("Min Delta(快): ", edit3);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit4 = new QLineEdit(params_[18], this);
			_edits << edit4;
			edit4->setValidator(validator);
			edit4->setEnabled(check->isChecked());
			_formLayout->addRow("Max Delta(快): ", edit4);
		}

		_checkboxes << check << check1 << check2 << check3;

		connect(check, &QCheckBox::clicked,
			[this, check, edit0, edit1, edit3, edit4, check1]()
		{
			auto flagChecked = check->isChecked();
			edit0->setEnabled(!flagChecked);
			edit1->setEnabled(flagChecked);
			edit3->setEnabled(flagChecked);
			edit4->setEnabled(flagChecked);
			check1->setEnabled(flagChecked);
		});
	}
	else if (type_ == StrategyTypeId::ENHANCED_FUTURE_HEDGE_DETECT_QUOTING_ADJUST_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto label = new QLabel("Offset paras:", this);
			_formLayout->addRow(label);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold(快): ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound(快): ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound(快): ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[3], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset(快): ", maxVegaOffsetLineEdit);
		}

		QLineEdit *edit0;
		{
			auto validator = new QDoubleValidator(this);
			edit0 = new QLineEdit(params_[4], this);
			_edits << edit0;
			edit0->setValidator(validator);
			_formLayout->addRow("Target Delta(快): ", edit0);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[5], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega(快): ", edit);
		}

		{
			auto label = new QLabel("\nFader paras:", this);
			_formLayout->addRow(label);
		}

		QCheckBox *check2, *check3;
		{
			check2 = new QCheckBox("Fade Base Spread?", this);
			bool convertSuccess;
			bool baseFadeFlag = params_[23].toInt(&convertSuccess);
			if (!convertSuccess) baseFadeFlag = false;
			check2->setChecked(baseFadeFlag);
			_formLayout->addRow(check2);
		}
		{
			check3 = new QCheckBox("Fade Vol Spread?", this);
			bool convertSuccess;
			bool volFadeFlag = params_[24].toInt(&convertSuccess);
			if (!convertSuccess) volFadeFlag = false;
			check3->setChecked(volFadeFlag);
			_formLayout->addRow(check3);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[6], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Self Pos. Weight(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Parity Pos. Weight(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Neighbor Pos. Weight(快): ", edit);
		}

		{
			auto label = new QLabel("\nPanic mode paras:", this);
			_formLayout->addRow(label);
		}

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[9], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Time Window(ms)(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[10], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Single Panic Multiplier(快): ", edit);
		}

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[11], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Max Panic Times(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[12], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Delta Chg.(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[13], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Delta Ttl.(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[14], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Vega Chg.(快): ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[15], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Panic Vega Ttl.(快): ", edit);
		}

		{
			auto label = new QLabel("\nHedge paras:", this);
			_formLayout->addRow(label);
		}

		QCheckBox *check, *check1;
		{
			check = new QCheckBox("Auto Hedge?", this);
			bool convertSuccess;
			bool futureHedgeFlag = params_[21].toInt(&convertSuccess);
			if (!convertSuccess) futureHedgeFlag = false;
			check->setChecked(futureHedgeFlag);
			edit0->setEnabled(!check->isChecked());
			_formLayout->addRow(check);
		}

		{
			check1 = new QCheckBox("Hedge to Target?(快)", this);
			bool convertSuccess;
			bool targetHedgeFlag = params_[22].toInt(&convertSuccess);
			if (!convertSuccess) targetHedgeFlag = false;
			check1->setEnabled(check->isChecked());
			check1->setChecked(targetHedgeFlag);
			_formLayout->addRow(check1);
		}

		QLineEdit *edit1, *edit3, *edit4;

		{
			auto validator = new QIntValidator(this);
			edit1 = new QLineEdit(params_[16], this);
			_edits << edit1;
			edit1->setValidator(validator);
			edit1->setEnabled(check->isChecked());
			_formLayout->addRow("Max Hedge Ticks(快): ", edit1);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit3 = new QLineEdit(params_[17], this);
			_edits << edit3;
			edit3->setValidator(validator);
			edit3->setEnabled(check->isChecked());
			_formLayout->addRow("Min Delta(快): ", edit3);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit4 = new QLineEdit(params_[18], this);
			_edits << edit4;
			edit4->setValidator(validator);
			edit4->setEnabled(check->isChecked());
			_formLayout->addRow("Max Delta(快): ", edit4);
		}

		{
			auto label = new QLabel("\nDetect paras:", this);
			_formLayout->addRow(label);
		}

		QCheckBox *check4;
		{
			check4 = new QCheckBox("Future Detect?", this);
			bool convertSuccess;
			bool futureDetectFlag = params_[25].toInt(&convertSuccess);
			if (!convertSuccess) futureDetectFlag = false;
			check4->setChecked(futureDetectFlag);
			_formLayout->addRow(check4);
		}

		QLineEdit *edit5;
		{
			auto validator = new QIntValidator(this);
			edit5 = new QLineEdit(params_[19], this);
			_edits << edit5;
			edit5->setValidator(validator);
			edit5->setEnabled(check4->isChecked());
			_formLayout->addRow("Detect Num Of Ticks(快): ", edit5);
		}
		QLineEdit *edit6;
		{
			auto validator = new QIntValidator(this);
			edit6 = new QLineEdit(params_[20], this);
			_edits << edit6;
			edit6->setValidator(validator);
			edit6->setEnabled(check4->isChecked());
			_formLayout->addRow("Detect Requote Time(ms)(快): ", edit6);
		}

		_checkboxes << check << check1 << check2 << check3 << check4;

		connect(check4, &QCheckBox::clicked,
			[this, check4, edit5, edit6]()
		{
			auto flagChecked = check4->isChecked();
			edit5->setEnabled(flagChecked);
			edit6->setEnabled(flagChecked);
		});

		connect(check, &QCheckBox::clicked,
			[this, check, edit0, edit1, edit3, edit4, check1]()
		{
			auto flagChecked = check->isChecked();
			edit0->setEnabled(!flagChecked);
			edit1->setEnabled(flagChecked);
			edit3->setEnabled(flagChecked);
			edit4->setEnabled(flagChecked);
			check1->setEnabled(flagChecked);
		});
	}
	else if (type_ == StrategyTypeId::SPIKE_DETECTION_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold: ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << deltaFadeLowerBoundLineEdit;
			deltaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Lower Bound: ", deltaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << deltaFadeUpperBoundLineEdit;
			deltaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Upper Bound: ", deltaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxDeltaOffsetTickLineEdit = new QLineEdit(params_[3], this);
			_edits << maxDeltaOffsetTickLineEdit;
			maxDeltaOffsetTickLineEdit->setValidator(validator);
			_formLayout->addRow("Max Delta Offset: ", maxDeltaOffsetTickLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[4], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound: ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[5], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound: ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[6], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset: ", maxVegaOffsetLineEdit);
		}

		QLineEdit *edit0;
		{
			auto validator = new QDoubleValidator(this);
			edit0 = new QLineEdit(params_[7], this);
			_edits << edit0;
			edit0->setValidator(validator);
			_formLayout->addRow("Target Delta: ", edit0);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega: ", edit);
		}

		QCheckBox* check;
		{
			check = new QCheckBox("Auto Hedge?", this);
			_checkboxes << check;
			bool convertSuccess;
			bool futureHedgeFlag = params_[13].toInt(&convertSuccess);
			if (!convertSuccess) futureHedgeFlag = false;
			check->setChecked(futureHedgeFlag);
			edit0->setEnabled(!check->isChecked());
			_formLayout->addRow(check);
		}

		QLineEdit *edit1, *edit2, *edit3, *edit4;

		{
			auto validator = new QIntValidator(this);
			edit1 = new QLineEdit(params_[9], this);
			_edits << edit1;
			edit1->setValidator(validator);
			edit1->setEnabled(check->isChecked());
			_formLayout->addRow("Max Hedge Ticks: ", edit1);
		}

		{
			auto validator = new QIntValidator(this);
			edit2 = new QLineEdit(params_[10], this);
			_edits << edit2;
			edit2->setValidator(validator);
			edit2->setEnabled(check->isChecked());
			_formLayout->addRow("Trend Detect Ticks: ", edit2);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit3 = new QLineEdit(params_[11], this);
			_edits << edit3;
			edit3->setValidator(validator);
			edit3->setEnabled(check->isChecked());
			_formLayout->addRow("Min Delta: ", edit3);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit4 = new QLineEdit(params_[12], this);
			_edits << edit4;
			edit4->setValidator(validator);
			edit4->setEnabled(check->isChecked());
			_formLayout->addRow("Max Delta: ", edit4);
		}

		QCheckBox* check2;
		{
			check2 = new QCheckBox("Detect Defend?", this);
			_checkboxes << check2;
			bool convertSuccess;
			bool defendFlag = params_[14].toInt(&convertSuccess);
			if (!convertSuccess) defendFlag = false;
			check2->setChecked(defendFlag);
			check2->setEnabled(check->isChecked());
			_formLayout->addRow(check2);
		}

		connect(check, &QCheckBox::clicked,
			[this, check, edit0, edit1, edit2, edit3, edit4, check2]()
		{
			auto flagChecked = check->isChecked();
			edit0->setEnabled(!flagChecked);
			edit1->setEnabled(flagChecked);
			edit2->setEnabled(flagChecked);
			edit3->setEnabled(flagChecked);
			edit4->setEnabled(flagChecked);
			check2->setEnabled(flagChecked);
		});
	}
	else if (type_ == StrategyTypeId::FUTURE_MARKETMAKING_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[0], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Requote ticks(0是变化就重报): ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[1], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Fall back ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[2], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Limit up-down protect ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[3], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Max Position: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[4], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Hedge Protection Ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[5], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Min Join Volume: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[6], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("MA Window Size: ", edit);
		}

		{
			auto label = new QLabel("\nLoss wait paras:", this);
			_formLayout->addRow(label);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("单位亏损等待时间(ms): ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("原地成交等待时间(ms): ", edit);
		}

		{
			auto label = new QLabel("\nDouble orders paras:", this);
			_formLayout->addRow(label);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[9], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("最大义务价差ticks(0是不限制): ", edit);
		}
		QLineEdit *edit15;
		{
			auto validator = new QIntValidator(this);
			edit15 = new QLineEdit(params_[15], this);
			edit15->setValidator(validator);
			_formLayout->addRow("最小报价价差ticks(0是不限制): ", edit15);
		}
		QCheckBox* check;
		{
			check = new QCheckBox("双层单报价?", this);
			_checkboxes << check;
			bool convertSuccess;
			bool oneVolumeOrderFlag = params_[16].toInt(&convertSuccess);
			if (!convertSuccess) oneVolumeOrderFlag = false;
			check->setChecked(oneVolumeOrderFlag);
			_formLayout->addRow(check);
		}
		QLineEdit *edit10, *edit11;
		{
			auto validator = new QIntValidator(this);
			edit10 = new QLineEdit(params_[10], this);
			edit10->setValidator(validator);
			edit10->setEnabled(check->isChecked());
			_edits << edit10;
			_formLayout->addRow("一手单join量: ", edit10);
		}
		{
			auto validator = new QIntValidator(this);
			edit11 = new QLineEdit(params_[11], this);
			edit11->setValidator(validator);
			edit11->setEnabled(check->isChecked());
			_edits << edit11;
			_formLayout->addRow("一手单最小报价价差ticks(0是不限制): ", edit11);
		}
		connect(check, &QCheckBox::clicked,
			[this, check, edit10, edit11]()
		{
			auto flagChecked = check->isChecked();
			edit10->setEnabled(flagChecked);
			edit11->setEnabled(flagChecked);
		});

		{
			auto label = new QLabel("\nLarge loss stop paras:", this);
			_formLayout->addRow(label);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[12], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("大亏损停止报价时间窗口(s): ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[13], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("大亏损阈值: ", edit);
		}
		{
			auto label = new QLabel("\nAuto re-quote paras:", this);
			_formLayout->addRow(label);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[14], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Time to Auto Re-quote(ms): ", edit);
		}
		_edits << edit15;
	}
	else if (type_ == StrategyTypeId::FLEXIBLE_HEDGE_FUTURE_MARKET_MAKING_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto check = new QCheckBox("双层报价开关", this);
			_checkboxes << check;
			check->setChecked(params_[20].toInt());
			_formLayout->addRow(check);
		}
		{
			auto check = new QCheckBox("策略停止时快冲开关", this);
			_checkboxes << check;
			check->setChecked(params_[21].toInt());
			_formLayout->addRow(check);
		}
		{
			auto check = new QCheckBox("激进基差报价开关", this);
			_checkboxes << check;
			check->setChecked(params_[22].toInt());
			_formLayout->addRow(check);
		}
		
		{
			auto check = new QCheckBox("No cross开关", this);
			_checkboxes << check;
			check->setChecked(params_[23].toInt());
			_formLayout->addRow(check);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[0], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("重报阈值ticks(0是变化就重报): ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[1], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Fall-back ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[2], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("停板保护ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[3], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Max Position: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[4], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("对冲保护ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[5], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("最大义务价差ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[6], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("MA Window Size: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("义务单join手数: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("义务单最小价差ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[9], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("价差单join手数: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[10], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("价差单最小价差ticks: ", edit);
		}

		{
			auto label = new QLabel("\n灵活对冲参数:", this);
			_formLayout->addRow(label);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[11], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("可容忍不对冲敞口手数: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[12]);
			edit->setValidator(validator);
			_edits << edit;
			//_formLayout->addRow("盘口稳定五档深度阈值: ", edit);
		}
		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[13]);
			edit->setValidator(validator);
			_edits << edit;
			//_formLayout->addRow("盘口稳定五档委比阈值: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[14], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("挂单对冲盈利ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[15], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("止损判定价差ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[16], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("原地挂单对冲敞口阈值: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[17], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("单边挂单止损tick漂移时间/s: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[18], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("小成交止损时间/ms: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[19], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Base MA Window Size: ", edit);
		}
	}
	else if (type_ == StrategyTypeId::FUTURE_MARKETMAKING_QUOTE_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[0], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Requote ticks(1是变化就重报): ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[1], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Fall back ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[2], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Limit up-down protect ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[3], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Max Position: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[4], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Hedge Protection Ticks: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[5], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Min Join Volume: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[6], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("MA Window Size: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Max Quote Tick: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("单位亏损等待时间(ms): ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[9], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Time to Auto Re-quote(ms): ", edit);
		}
	}
	else if (type_ == StrategyTypeId::LIMIT_FISHING_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[0], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Fishing volumes: ", edit);
		}
		{
			auto validator = new QIntValidator(this);
			auto edit = new QLineEdit(params_[1], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("MA window: ", edit);
		}
		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[2], this);
			edit->setValidator(validator);
			_edits << edit;
			_formLayout->addRow("Protect Ratio/%: ", edit);
		}
	}
	else if (type_ == StrategyTypeId::AUTO_CLOSE_QUOTING_ADJUST_STRATEGY)
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		{
			auto validator = new QIntValidator(this);
			auto maxSpreadLineEdit = new QLineEdit(params_[0], this);
			_edits << maxSpreadLineEdit;
			maxSpreadLineEdit->setValidator(validator);
			_formLayout->addRow("Max Spread Threshold: ", maxSpreadLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeLowerBoundLineEdit = new QLineEdit(params_[1], this);
			_edits << deltaFadeLowerBoundLineEdit;
			deltaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Lower Bound: ", deltaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto deltaFadeUpperBoundLineEdit = new QLineEdit(params_[2], this);
			_edits << deltaFadeUpperBoundLineEdit;
			deltaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Delta Fade Upper Bound: ", deltaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QIntValidator(this);
			auto maxDeltaOffsetTickLineEdit = new QLineEdit(params_[3], this);
			_edits << maxDeltaOffsetTickLineEdit;
			maxDeltaOffsetTickLineEdit->setValidator(validator);
			_formLayout->addRow("Max Delta Offset: ", maxDeltaOffsetTickLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeLowerBoundLineEdit = new QLineEdit(params_[4], this);
			_edits << vegaFadeLowerBoundLineEdit;
			vegaFadeLowerBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Lower Bound: ", vegaFadeLowerBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto vegaFadeUpperBoundLineEdit = new QLineEdit(params_[5], this);
			_edits << vegaFadeUpperBoundLineEdit;
			vegaFadeUpperBoundLineEdit->setValidator(validator);
			_formLayout->addRow("Vega Fade Upper Bound: ", vegaFadeUpperBoundLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto maxVegaOffsetLineEdit = new QLineEdit(params_[6], this);
			_edits << maxVegaOffsetLineEdit;
			maxVegaOffsetLineEdit->setValidator(validator);
			_formLayout->addRow("Max Vega Offset: ", maxVegaOffsetLineEdit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[7], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Delta: ", edit);
		}

		{
			auto validator = new QDoubleValidator(this);
			auto edit = new QLineEdit(params_[8], this);
			_edits << edit;
			edit->setValidator(validator);
			_formLayout->addRow("Target Vega: ", edit);
		}

		QLineEdit* edit1;
		QCheckBox* check;
		{
			check = new QCheckBox("Auto Close?", this);
			_checkboxes << check;
			bool convertSuccess;
			bool futureHedgeFlag = params_[10].toInt(&convertSuccess);
			if (!convertSuccess) futureHedgeFlag = false;
			check->setChecked(futureHedgeFlag);
			_formLayout->addRow(check);
		}

		{
			auto validator = new QDoubleValidator(this);
			edit1 = new QLineEdit(params_[9], this);
			_edits << edit1;
			edit1->setValidator(validator);
			_formLayout->addRow("Auto Close Max Tick: ", edit1);
			edit1->setEnabled(check->isChecked());
		}
		connect(check, &QCheckBox::clicked, [this, check, edit1]()
		{
			auto flagChecked = check->isChecked();
			edit1->setEnabled(flagChecked);
		});
	}
	else
	{
		auto paraTab = new QWidget();
		auto _formLayout = new QFormLayout();
		paraTab->setLayout(_formLayout);
		_paraTabs->addTab(paraTab, "para");

		int index = 0;
		for (auto& param : params_)
		{
			auto paramName = index < paramNames_.size() ? paramNames_[index] : "para" + QString::number(index);
			auto lineEdit = new QLineEdit(param, this);
			_formLayout->addRow(paramName + ":", lineEdit);
			_edits << lineEdit;
			++index;
		}
	}
}

QString EditStrategyParameterDialog::getData() const
{
	QString ret;
	QTextStream ss(&ret);
	for (auto edit : _edits)
	{
		ss << edit->text() << INNER_LEVEL_1_DELIMINATOR;
	}
	for (auto check : _checkboxes)
	{
		ss << QString::number(check->isChecked()) << INNER_LEVEL_1_DELIMINATOR;
	}
	return ret;
}

void EditStrategyParameterDialog::accept()
{
	StrategyDataModel::getInstance().setParameter(*_pStrategy, getData());
	_pStrategy->editWindow = Q_NULLPTR;
	QDialog::accept();
}

void EditStrategyParameterDialog::reject()
{
	_pStrategy->editWindow = Q_NULLPTR;
	QDialog::reject();
}