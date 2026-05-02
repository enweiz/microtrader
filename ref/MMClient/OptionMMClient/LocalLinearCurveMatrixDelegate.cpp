#include "LocalLinearCurveMatrixDelegate.h"
#include "BetaMatrixDialog.h"

#include <QTableView>

LocalLinearCurveMatrixDelegate::LocalLinearCurveMatrixDelegate(QObject *parent)
	: QStyledItemDelegate(parent)
{
}

LocalLinearCurveMatrixDelegate::~LocalLinearCurveMatrixDelegate()
{
}

QWidget* LocalLinearCurveMatrixDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	if (index.row() == 4)
	{
		auto editor = new BetaMatrixDialog(parent);
		return editor;
	}
	else
	{
		return QStyledItemDelegate::createEditor(parent, option, index);
	}
}

void LocalLinearCurveMatrixDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
	if (index.row() == 4)
	{
		QMap<double, FittingParameters> paramMatrix = index.data(Qt::UserRole).value <QMap<double, FittingParameters>>();
		dynamic_cast<BetaMatrixDialog*>(editor)->setData(paramMatrix);
	}
	else
	{
		QStyledItemDelegate::setEditorData(editor, index);
	}
}