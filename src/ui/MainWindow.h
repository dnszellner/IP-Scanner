// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HostFilterProxy.h"
#include "ResultsModel.h"
#include "ScanOptions.h"
#include "Scanner.h"

#include <QComboBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QProgressBar>
#include <QResizeEvent>
#include <QTabWidget>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>

class DesktopNotifier;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void changeEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // Scanner controls
    void onScanClicked();
    void onPauseClicked();
    void onStopClicked();
    void onContinuousToggled(bool enabled);
    void onAutoDetectIpClicked();

    // Scanner events
    void onScanStarted(int totalHosts);
    void onHostDiscovered(const HostInfo &host);
    void onProgressChanged(int scanned, int total);
    void onScanCycleCompleted(int cycle);
    void onScanFinished();
    void onScanPaused();
    void onScanResumed();
    void onScanStopped();

    // UI actions
    void onSearchTextChanged(const QString &text);
    void onFilterStatusChanged(int index);
    void onExpandAll();
    void onCollapseAll();
    void onClearResults();
    void onOptionsClicked();
    void onAboutClicked();

    // Export & File
    void onExportCsv();
    void onExportHtml();
    void onExportXml();
    void onExportJson();
    void onLoadRanges();

    // Context menu & launcher actions
    void onTreeDoubleClicked(const QModelIndex &proxyIndex);
    void onShareButtonClicked(const HostInfo &host, const ShareInfo &share);
    void onTreeContextMenu(const QPoint &pos);
    void onAddFavorite();
    void onRemoveFavorite();
    void onEditComment();
    void onCopyIp();
    void onCopyMac();
    void onCopyAll();
    void onExploreShares();
    void onOpenHttp();
    void onOpenHttps();
    void onOpenFtp();
    void onLaunchRdp();
    void onLaunchSsh();
    void onLaunchTelnet();
    void onLaunchVnc();
    void onLivePing();
    void onPingLog();
    void onLiveTraceroute();
    void onWakeOnLan();
    void onRemoteShutdown();

private:
    using ExportFunction = bool (*)(const QString &filePath, const QVector<HostInfo> &hosts);
    void exportResults(const QString &dialogTitle, const QString &defaultFileName,
                       const QString &fileFilter, ExportFunction exporter);

    void setupUi();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void retranslateUi();
    void updateAccessibleTexts();
    void updateToolbarOverflow();
    void updateHamburgerIndicator();
    void updateIpRangeWidth();
    void populateOverflowMenu();
    void updateCounters();
    void populateCachedResults();
    void saveCachedResults();
    void populateFavoritesTab();
    QTreeView *currentTreeView() const;
    HostInfo selectedHost(QModelIndex *outIndex = nullptr) const;

    Scanner m_scanner;
    ScanOptions m_options;
    DesktopNotifier *m_notifier = nullptr;

    // Menu bar menus & actions (updated in-place for KDE Global Menu / DBusMenu compatibility)
    QMenu *m_fileMenu = nullptr;
    QAction *m_filePauseAction = nullptr;
    QAction *m_fileContinuousAction = nullptr;
    QAction *m_loadRangesAct = nullptr;
    QMenu *m_exportMenu = nullptr;
    QAction *m_exportCsvAct = nullptr;
    QAction *m_exportHtmlAct = nullptr;
    QAction *m_exportXmlAct = nullptr;
    QAction *m_exportJsonAct = nullptr;
    QAction *m_exitAct = nullptr;

    QMenu *m_viewMenu = nullptr;
    QAction *m_expandAllAct = nullptr;
    QAction *m_collapseAllAct = nullptr;
    QAction *m_clearResultsAct = nullptr;

    QMenu *m_settingsMenu = nullptr;
    QAction *m_optionsAct = nullptr;
    QAction *m_helpAboutAct = nullptr;

    // Toolbar & overflow controls
    QToolBar *m_toolBar = nullptr;
    QAction *m_scanAction = nullptr;
    QAction *m_pauseAction = nullptr;
    QAction *m_continuousAction = nullptr;
    QComboBox *m_ipRangeCombo = nullptr;
    QAction *m_ipRangeAction = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QAction *m_searchAction = nullptr;
    QComboBox *m_statusFilterCombo = nullptr;
    QAction *m_statusFilterAction = nullptr;
    QToolButton *m_hamburgerBtn = nullptr;
    QAction *m_hamburgerAction = nullptr;
    QMenu *m_overflowMenu = nullptr;

    QTabWidget *m_tabs = nullptr;
    QTreeView *m_resultsTree = nullptr;
    QTreeView *m_favoritesTree = nullptr;

    ResultsModel *m_resultsModel = nullptr;
    HostFilterProxy *m_resultsProxy = nullptr;

    ResultsModel *m_favoritesModel = nullptr;
    HostFilterProxy *m_favoritesProxy = nullptr;

    // Status bar
    QLabel *m_statusLabel = nullptr;
    QLabel *m_countsLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QElapsedTimer m_progressUiTimer;
};
