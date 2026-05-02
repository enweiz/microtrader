#pragma once
#include <QDialog>
#include <QMouseEvent>
#include <QMenu>
#include <QRubberBand>
class FramelessDialog : public QDialog
{
public:
	FramelessDialog(QWidget *parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags()) : QDialog(parent, f)
	{
		setWindowFlags(Qt::FramelessWindowHint);
		setSizeGripEnabled(true); 		
	};
	virtual ~FramelessDialog() = default; 
	 
protected:
	void install_all_event(QObject *obj)
	{
		QObjectList list;
		list.append(obj);
		while (list.size() > 0)
		{
			QObject* obj = list.takeFirst();
			if (qobject_cast<QRubberBand*>(obj) != nullptr)
			{
				continue;
			}
			obj->installEventFilter(this);
			list += obj->children();
		} 
	}

	void showEvent(QShowEvent *) {
		if (!installedEventFilter)
		{
			installedEventFilter = true;
			install_all_event(this);
		}	
	}

	bool eventFilter(QObject *obj_, QEvent *event)
	{
		switch (event->type())
		{ 
			case QEvent::MouseButtonPress:
			{
				if (((QMouseEvent*)event)->button() == Qt::LeftButton)
					last_mouse_position_ = ((QMouseEvent*)event)->globalPos();
			}
			break;
			case QEvent::MouseButtonRelease:
			{
				if (!last_mouse_position_.isNull()) {
					last_mouse_position_ = QPoint();
				}
			}
			break;
		}
		return false;
	}

	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton)
			last_mouse_position_ = event->globalPos(); 
	}

	void mouseMoveEvent(QMouseEvent *event) override
	{
		if (!event->buttons().testFlag(Qt::LeftButton) || last_mouse_position_.isNull())
			return;
		const QPoint position = pos() + event->globalPos() - last_mouse_position_; //the position of mainfrmae + (current_mouse_position - last_mouse_position)
		move(position.x(), position.y());
		last_mouse_position_ = event->globalPos();
	}
	 

	void contextMenuEvent(QContextMenuEvent *event) override
	{
		auto menu = new QMenu(this);
		auto closeAction = new QAction("关闭", menu);
		auto maxAction = new QAction("最大化", menu);
		auto minAction = new QAction("最小化", menu);
		auto normalAction = new QAction("还原", menu);
		connect(closeAction, &QAction::triggered, this, &QDialog::close);
		connect(maxAction, &QAction::triggered, this, &QDialog::showMaximized);
		connect(minAction, &QAction::triggered, this, &QDialog::showMinimized);
		connect(normalAction, &QAction::triggered, this, &QDialog::showNormal);
		menu->addAction(closeAction);
		menu->addAction(maxAction);
		menu->addAction(minAction);
		menu->addAction(normalAction);
		menu->move(cursor().pos()); //让菜单显示的位置在鼠标的坐标上
		menu->show();
	}

private:
	QPoint last_mouse_position_;
	bool   installedEventFilter = false;
};