#include "mainwindow.hpp"
#include <QDockWidget>
#include <QFileSystemModel>
#include <QListWidget>
#include <QMenuBar>
#include <QSplitter>
#include <QToolBar>
#include <QTreeView>
#include <qaction.h>
#include <qboxlayout.h>
#include <qdir.h>
#include <qicon.h>
#include <qlabel.h>
#include <qlistwidget.h>
#include <qmainwindow.h>
#include <qnamespace.h>
#include <qpixmap.h>
#include <qwidget.h>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
  resize(600, 400);
}

MainWindow::~MainWindow() = default;
