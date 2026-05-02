#include "AbnormalNoticeDelegate.h"
#include <QMouseEvent>

bool AbnormalNoticeDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
	switch (event->type())
	{
	case QEvent::MouseButtonPress:
	{
		auto& pNoticeData = index.data(Qt::UserRole).value<AbnormalNoticeData>();
		if (pNoticeData.status == AbnormalStatus::UNHANDLED)
		{
			// 原逻辑没有考虑多线程push_back数据情况，pNoticeData.id与数组编号可能不一一对应 [7/8/2020 liujl5]
			//AbnormalNoticeDataModel::getInstance().doHandle(pNoticeData.id);
			QModelIndex indexM = index;
			QSortFilterProxyModel* proxyModel = dynamic_cast<QSortFilterProxyModel*>(model);
			if(proxyModel != nullptr)
			{
				indexM = proxyModel->mapToSource(indexM); 
			} 
			AbnormalNoticeDataModel::getInstance().doHandle(indexM.row());
		}

	
	}
		break;
	default:
		break;
	}

	return true;
}
