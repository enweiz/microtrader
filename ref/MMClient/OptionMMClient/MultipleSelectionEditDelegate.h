#pragma once

#include <QStyledItemDelegate>
#include <QTableView>
#include <QLineEdit>
#include <QMap>
#include <QVector>
#include <QSettings>

class MultipleSelectionEditDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	MultipleSelectionEditDelegate(QObject *parent = 0);
	QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option, 
		const QModelIndex &index) const override;
	void setEditorData(QWidget *editor, const QModelIndex &index) const override;
	void destroyEditor(QWidget *editor, const QModelIndex &index) const override;
	bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index) override;
	bool eventFilter(QObject *object, QEvent *event) override;

private:
	mutable QLineEdit * _currentEdit = nullptr;
	mutable QMap<QModelIndex, QLineEdit*> _openedEditors;
	int _key;

private slots:
	void onEditingFinish();

signals:
	void editorOpenedForIndex(const QModelIndex&) const;
	void editorClosedForIndex(const QModelIndex&) const;
	void focusedEditorClose() const;
};
