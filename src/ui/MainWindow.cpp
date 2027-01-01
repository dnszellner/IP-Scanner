// SPDX-License-Identifier: GPL-3.0-or-later
#include "MainWindow.h"
#include "AppIcons.h"
#include "CommentStore.h"
#include "DesktopNotifier.h"
#include "Exporter.h"
#include "LanguageManager.h"
#include "Launcher.h"
#include "NetworkInfo.h"
#include "OuiDatabase.h"
#include "SettingsDialog.h"
#include "ShareButtonsDelegate.h"
#include "ShutdownDialog.h"
#include "ThemeManager.h"
#include "ThemeSupport.h"
#include "WakeOnLan.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPaintEvent>
#include <QPolygonF>
#include <QSettings>
#include <QShortcut>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidgetAction>

namespace {

QColor resolveUiAccentColor(const QPalette &palette)
{
    const bool dark = palette.color(QPalette::Base).lightness() < 128;
#ifdef Q_OS_WIN
    const QColor winAccent = ThemeSupport::queryWindowsAccentColor(dark);
    if (winAccent.isValid())
        return winAccent;
#else
    Q_UNUSED(dark);
#endif
    const QColor hl = palette.color(QPalette::Highlight);
    return hl.isValid() ? hl : QColor(0x00, 0x78, 0xD4);
}

/// Overflow menu that draws a crisp trailing checkmark on checked actions
/// (which carry leading icons and would otherwise hide their checked indicator).
class OverflowMenu final : public QMenu
{
public:
    explicit OverflowMenu(QWidget *parent = nullptr)
        : QMenu(parent)
    {
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QMenu::paintEvent(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QPalette pal = palette();
        const QColor accent = resolveUiAccentColor(pal);
        const QAction *active = activeAction();
#ifdef Q_OS_WIN
        const bool solidHoverSelection = (ThemeManager::instance().styleMode() == StyleMode::Fusion);
#else
        const bool solidHoverSelection = true;
#endif

        for (QAction *act : actions()) {
            if (!act || !act->isVisible() || !act->isCheckable() || !act->isChecked())
                continue;
            const QRect r = actionGeometry(act);
            if (!r.isValid())
                continue;

            QColor checkColor = accent;
            if (active == act && solidHoverSelection)
                checkColor = pal.color(QPalette::HighlightedText);

            const int checkSize = 12;
            const qreal cx = r.right() - 12.0 - checkSize;
            const qreal cy = r.top() + (r.height() - checkSize) / 2.0;

            painter.setPen(QPen(checkColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            QPolygonF checkPoly;
            checkPoly << QPointF(cx + 1.5, cy + 6.5)
                      << QPointF(cx + 4.8, cy + 10.0)
                      << QPointF(cx + 11.0, cy + 2.5);
            painter.drawPolyline(checkPoly);
        }
    }
};

void syncShareGroupSpans(QTreeView *tree, const QAbstractItemModel *proxy, const QModelIndex &hostProxyIdx)
{
    if (!tree || !proxy || !hostProxyIdx.isValid())
        return;
    const int childCount = proxy->rowCount(hostProxyIdx);
    for (int r = 0; r < childCount; ++r) {
        const QModelIndex childIdx = proxy->index(r, 0, hostProxyIdx);
        const bool isGroup = childIdx.data(ResultsModel::ItemTypeRole).toInt()
            == static_cast<int>(ModelItemType::ShareGroup);
        tree->setFirstColumnSpanned(r, hostProxyIdx, isGroup);
    }
}

void syncAllShareGroupSpans(QTreeView *tree, const QAbstractItemModel *proxy)
{
    if (!tree || !proxy)
        return;
    const int rows = proxy->rowCount();
    for (int r = 0; r < rows; ++r) {
        const QModelIndex hostIdx = proxy->index(r, 0);
        if (tree->isExpanded(hostIdx))
            syncShareGroupSpans(tree, proxy, hostIdx);
    }
}

/// Shared look and behaviour of the host trees (Results and Favorites tabs).
void configureHostTree(QTreeView *tree, HostFilterProxy *proxy)
{
    tree->setModel(proxy);
    tree->setFrameShape(QFrame::NoFrame);
    tree->setAlternatingRowColors(true);
    tree->setSortingEnabled(true);
    tree->setAllColumnsShowFocus(true);
    tree->setExpandsOnDoubleClick(false);
    tree->setMouseTracking(true);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);

    QHeaderView *header = tree->header();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(true);
    header->resizeSection(ResultsModel::ColStatus, 165);
    header->resizeSection(ResultsModel::ColName, 200);
    header->resizeSection(ResultsModel::ColIp, 140);
    header->resizeSection(ResultsModel::ColManufacturer, 220);
    header->resizeSection(ResultsModel::ColMac, 150);
    header->resizeSection(ResultsModel::ColIpv6, 200);
    header->resizeSection(ResultsModel::ColComments, 180);

    tree->sortByColumn(ResultsModel::ColIp, Qt::AscendingOrder);

    QObject::connect(tree, &QTreeView::expanded, tree, [tree, proxy](const QModelIndex &idx) {
        syncShareGroupSpans(tree, proxy, idx);
    });
    QObject::connect(proxy, &QAbstractItemModel::rowsInserted, tree, [tree, proxy](const QModelIndex &parent, int, int) {
        if (parent.isValid())
            syncShareGroupSpans(tree, proxy, parent);
    });
    QObject::connect(proxy, &QAbstractItemModel::modelReset, tree, [tree, proxy]() {
        syncAllShareGroupSpans(tree, proxy);
    });
    QObject::connect(proxy, &QAbstractItemModel::layoutChanged, tree, [tree, proxy]() {
        syncAllShareGroupSpans(tree, proxy);
    });
    QObject::connect(header, &QHeaderView::sectionResized, tree, [tree]() {
        tree->doItemsLayout();
    });
    QObject::connect(header, &QHeaderView::sectionMoved, tree, [tree]() {
        tree->doItemsLayout();
    });
}

void enrichHostMetadata(HostInfo &h)
{
    h.isLocalMachine = NetworkInfo::isLocalIp(h.ip);
    if (h.vendor.isEmpty() && !h.mac.isEmpty())
        h.vendor = OuiDatabase::instance().lookup(h.mac);
    if (h.comment.isEmpty()) {
        h.comment = CommentStore::instance().getComment(h.ipString());
        if (h.comment.isEmpty() && !h.mac.isEmpty())
            h.comment = CommentStore::instance().getComment(h.mac);
    }
}

/// First of the given ports that was detected as open on the host, or 0 if none.
quint16 firstOpenPort(const HostInfo &host, std::initializer_list<quint16> ports)
{
    for (quint16 p : ports) {
        if (host.hasService(p))
            return p;
    }
    return 0;
}

quint16 httpPort(const HostInfo &h) { return firstOpenPort(h, {80, 8080}); }
quint16 httpsPort(const HostInfo &h) { return firstOpenPort(h, {443, 8443}); }

/// Heuristic: remote shutdown needs Windows RPC/SMB, so only offer it on Windows for hosts exposing SMB/NetBIOS/RDP.
bool supportsRemoteShutdown(const HostInfo &h)
{
#ifdef Q_OS_WIN
    return !h.shares.isEmpty() || !h.netbiosName.isEmpty() || firstOpenPort(h, {139, 445, 3389}) != 0;
#else
    Q_UNUSED(h);
    return false;
#endif
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("OpenIPScanner"));
    setWindowIcon(AppIcons::appWindowIcon());
    setMinimumSize(420, 320);
    resize(1080, 680);

    // Load persisted options
    QSettings settings;
    m_options.load(settings);

    setupUi();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();

    const QByteArray geom = settings.value(QStringLiteral("Window/geometry")).toByteArray();
    if (!geom.isEmpty())
        restoreGeometry(geom);
    const QByteArray resHeader = settings.value(QStringLiteral("Window/resultsHeaderStateV2")).toByteArray();
    if (!resHeader.isEmpty() && m_resultsTree && m_resultsTree->header())
        m_resultsTree->header()->restoreState(resHeader);
    const QByteArray favHeader = settings.value(QStringLiteral("Window/favoritesHeaderStateV2")).toByteArray();
    if (!favHeader.isEmpty() && m_favoritesTree && m_favoritesTree->header())
        m_favoritesTree->header()->restoreState(favHeader);

    updateAccessibleTexts();

    m_notifier = new DesktopNotifier(this);
    m_notifier->setEnabled(m_options.enableNotifications);
    connect(m_notifier, &DesktopNotifier::activateRequested, this, [this]() {
        if (isMinimized())
            showNormal();
        raise();
        activateWindow();
    });

    // Scanner signals
    connect(&m_scanner, &Scanner::scanStarted, this, &MainWindow::onScanStarted);
    connect(&m_scanner, &Scanner::hostDiscovered, this, &MainWindow::onHostDiscovered);
    connect(&m_scanner, &Scanner::progressChanged, this, &MainWindow::onProgressChanged);
    connect(&m_scanner, &Scanner::scanCycleCompleted, this, &MainWindow::onScanCycleCompleted);
    connect(&m_scanner, &Scanner::scanFinished, this, &MainWindow::onScanFinished);
    connect(&m_scanner, &Scanner::scanPaused, this, &MainWindow::onScanPaused);
    connect(&m_scanner, &Scanner::scanResumed, this, &MainWindow::onScanResumed);
    connect(&m_scanner, &Scanner::scanStopped, this, &MainWindow::onScanStopped);

    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, &MainWindow::retranslateUi);

    // Initial populate
    populateCachedResults();
    populateFavoritesTab();
    onAutoDetectIpClicked();
    updateToolbarOverflow();
}

MainWindow::~MainWindow()
{
    m_scanner.disconnect(this);
    m_scanner.stopScan();

    saveCachedResults();
    QSettings settings;
    settings.setValue(QStringLiteral("Window/geometry"), saveGeometry());
    if (m_resultsTree && m_resultsTree->header())
        settings.setValue(QStringLiteral("Window/resultsHeaderStateV2"), m_resultsTree->header()->saveState());
    if (m_favoritesTree && m_favoritesTree->header())
        settings.setValue(QStringLiteral("Window/favoritesHeaderStateV2"), m_favoritesTree->header()->saveState());
    m_options.save(settings);
    settings.sync();
}

void MainWindow::setupUi()
{
    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
#ifndef Q_OS_WIN
    m_tabs->setContentsMargins(0, 2, 0, 0);
#endif
    setCentralWidget(m_tabs);

    // Persistent scan control actions owned by MainWindow (shared by menu bar and toolbar)
    m_scanAction = new QAction(AppIcons::play(), tr("&Scan"), this);
    m_scanAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return));
    connect(m_scanAction, &QAction::triggered, this, &MainWindow::onScanClicked);

    m_pauseAction = new QAction(AppIcons::pause(), tr("&Pause"), this);
    m_pauseAction->setEnabled(false);
    connect(m_pauseAction, &QAction::triggered, this, &MainWindow::onPauseClicked);

    m_filePauseAction = new QAction(AppIcons::pause(), tr("&Pause"), this);
    m_filePauseAction->setEnabled(false);
    connect(m_filePauseAction, &QAction::triggered, this, &MainWindow::onPauseClicked);
    connect(m_pauseAction, &QAction::changed, this, [this]() {
        if (!m_filePauseAction)
            return;
        m_filePauseAction->setIcon(m_pauseAction->icon());
        m_filePauseAction->setText(m_pauseAction->text());
        m_filePauseAction->setEnabled(m_scanner.isScanning());
        m_filePauseAction->setToolTip(m_pauseAction->toolTip());
    });

    m_continuousAction = new QAction(AppIcons::continuous(), tr("&Continuous"), this);
    m_continuousAction->setCheckable(true);
    m_continuousAction->setChecked(false);
    m_continuousAction->setToolTip(tr("Continuously repeat the scan until paused or stopped"));
    connect(m_continuousAction, &QAction::toggled, this, &MainWindow::onContinuousToggled);

    m_fileContinuousAction = new QAction(AppIcons::continuous(), tr("&Continuous Scan"), this);
    m_fileContinuousAction->setCheckable(true);
    m_fileContinuousAction->setChecked(false);
    m_fileContinuousAction->setToolTip(tr("Continuously repeat the scan until paused or stopped"));
    connect(m_fileContinuousAction, &QAction::toggled, m_continuousAction, &QAction::setChecked);
    connect(m_continuousAction, &QAction::toggled, m_fileContinuousAction, &QAction::setChecked);

    // Tab 1: Results
    m_resultsTree = new QTreeView(this);
    m_resultsModel = new ResultsModel(this);
    m_resultsProxy = new HostFilterProxy(this);
    m_resultsProxy->setSourceModel(m_resultsModel);
    configureHostTree(m_resultsTree, m_resultsProxy);
    auto *resDelegate = new ShareButtonsDelegate(m_resultsTree);
    m_resultsTree->setItemDelegate(resDelegate);
    resDelegate->attachToView(m_resultsTree);
    connect(resDelegate, &ShareButtonsDelegate::shareClicked, this, &MainWindow::onShareButtonClicked);

    connect(m_resultsTree, &QTreeView::doubleClicked, this, &MainWindow::onTreeDoubleClicked);
    connect(m_resultsTree, &QTreeView::customContextMenuRequested, this, &MainWindow::onTreeContextMenu);

    m_tabs->addTab(m_resultsTree, AppIcons::results(), tr("Results"));

    // Tab 2: Favorites
    m_favoritesTree = new QTreeView(this);
    m_favoritesModel = new ResultsModel(this);
    m_favoritesProxy = new HostFilterProxy(this);
    m_favoritesProxy->setSourceModel(m_favoritesModel);
    configureHostTree(m_favoritesTree, m_favoritesProxy);
    auto *favDelegate = new ShareButtonsDelegate(m_favoritesTree);
    m_favoritesTree->setItemDelegate(favDelegate);
    favDelegate->attachToView(m_favoritesTree);
    connect(favDelegate, &ShareButtonsDelegate::shareClicked, this, &MainWindow::onShareButtonClicked);

    connect(m_favoritesTree, &QTreeView::doubleClicked, this, &MainWindow::onTreeDoubleClicked);
    connect(m_favoritesTree, &QTreeView::customContextMenuRequested, this, &MainWindow::onTreeContextMenu);

    m_tabs->addTab(m_favoritesTree, AppIcons::star(), tr("Favorites"));

    // Keyboard accessibility shortcuts for tree views and search
    auto attachTreeEnterShortcuts = [this](QTreeView *tree) {
        auto activateTree = [this, tree]() {
            if (tree && tree->currentIndex().isValid())
                onTreeDoubleClicked(tree->currentIndex());
        };
        auto *enterShortcut = new QShortcut(QKeySequence(Qt::Key_Return), tree);
        enterShortcut->setContext(Qt::WidgetShortcut);
        connect(enterShortcut, &QShortcut::activated, this, activateTree);

        auto *numpadEnterShortcut = new QShortcut(QKeySequence(Qt::Key_Enter), tree);
        numpadEnterShortcut->setContext(Qt::WidgetShortcut);
        connect(numpadEnterShortcut, &QShortcut::activated, this, activateTree);
    };
    attachTreeEnterShortcuts(m_resultsTree);
    attachTreeEnterShortcuts(m_favoritesTree);

    auto *editCommentShortcut = new QShortcut(QKeySequence(Qt::Key_F2), this);
    editCommentShortcut->setContext(Qt::WindowShortcut);
    connect(editCommentShortcut, &QShortcut::activated, this, &MainWindow::onEditComment);

    auto *copyShortcut = new QShortcut(QKeySequence::Copy, this);
    copyShortcut->setContext(Qt::WindowShortcut);
    connect(copyShortcut, &QShortcut::activated, this, [this]() {
        QTreeView *tree = currentTreeView();
        if (tree && tree->hasFocus())
            onCopyIp();
    });

    auto *deleteFavShortcut = new QShortcut(QKeySequence::Delete, m_favoritesTree);
    deleteFavShortcut->setContext(Qt::WidgetShortcut);
    connect(deleteFavShortcut, &QShortcut::activated, this, &MainWindow::onRemoveFavorite);

    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    findShortcut->setContext(Qt::WindowShortcut);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        if (m_searchEdit && m_searchAction && m_searchAction->isVisible()) {
            m_searchEdit->setFocus(Qt::ShortcutFocusReason);
            m_searchEdit->selectAll();
        } else if (m_hamburgerBtn && m_hamburgerAction && m_hamburgerAction->isVisible()) {
            m_hamburgerBtn->showMenu();
        }
    });
}

void MainWindow::setupMenuBar()
{
    // Explicitly enable native/global menu bar export (e.g. KDE Plasma Global Menu / Freedesktop DBusMenu)
    menuBar()->setNativeMenuBar(true);
#ifndef Q_OS_WIN
    menuBar()->setContentsMargins(4, 2, 4, 2);
#endif

    if (!m_fileMenu) {
        // --- File Menu ---
        m_fileMenu = menuBar()->addMenu(tr("&File"));
        m_fileMenu->addAction(m_scanAction);
        m_fileMenu->addAction(m_filePauseAction);
        m_fileMenu->addAction(m_fileContinuousAction);
        m_fileMenu->addSeparator();

        m_loadRangesAct = m_fileMenu->addAction(AppIcons::openFile(), tr("&Load IP Ranges..."), this, &MainWindow::onLoadRanges);
        m_loadRangesAct->setShortcut(QKeySequence::Open);
        m_exportMenu = m_fileMenu->addMenu(AppIcons::exportIcon(), tr("&Export Results"));
        m_exportCsvAct = m_exportMenu->addAction(AppIcons::csvFile(), tr("Export as &CSV..."), this, &MainWindow::onExportCsv);
        m_exportHtmlAct = m_exportMenu->addAction(AppIcons::htmlFile(), tr("Export as &HTML Report..."), this, &MainWindow::onExportHtml);
        m_exportXmlAct = m_exportMenu->addAction(AppIcons::xmlFile(), tr("Export as &XML..."), this, &MainWindow::onExportXml);
        m_exportJsonAct = m_exportMenu->addAction(AppIcons::jsonFile(), tr("Export as &JSON..."), this, &MainWindow::onExportJson);
        m_fileMenu->addSeparator();
        m_exitAct = m_fileMenu->addAction(AppIcons::exitApp(), tr("E&xit"), this, &QWidget::close);
        m_exitAct->setShortcut(QKeySequence::Quit);
        m_exitAct->setMenuRole(QAction::QuitRole);

        // --- View Menu ---
        m_viewMenu = menuBar()->addMenu(tr("&View"));
        m_expandAllAct = m_viewMenu->addAction(AppIcons::expandAll(), tr("&Expand All"), this, &MainWindow::onExpandAll);
        m_collapseAllAct = m_viewMenu->addAction(AppIcons::collapseAll(), tr("&Collapse All"), this, &MainWindow::onCollapseAll);
        m_viewMenu->addSeparator();
        m_clearResultsAct = m_viewMenu->addAction(AppIcons::clear(), tr("Clear &Results"), this, &MainWindow::onClearResults);

        // --- Extras Menu (includes Options and Help/About items) ---
        m_settingsMenu = menuBar()->addMenu(tr("&Extras"));
        m_optionsAct = m_settingsMenu->addAction(AppIcons::settings(), tr("&Options..."), this, &MainWindow::onOptionsClicked);
        m_optionsAct->setMenuRole(QAction::PreferencesRole);

        m_helpAboutAct = m_settingsMenu->addAction(AppIcons::info(), tr("&Help and About..."), this, &MainWindow::onAboutClicked);
        m_helpAboutAct->setShortcut(QKeySequence::HelpContents);
        m_helpAboutAct->setMenuRole(QAction::AboutRole);
    } else {
        // Update existing menus & actions in-place so D-Bus Global Menu stays synchronized
        m_fileMenu->setTitle(tr("&File"));
        if (m_fileContinuousAction) {
            m_fileContinuousAction->setText(tr("&Continuous Scan"));
            m_fileContinuousAction->setToolTip(tr("Continuously repeat the scan until paused or stopped"));
        }
        m_loadRangesAct->setText(tr("&Load IP Ranges..."));
        m_exportMenu->setTitle(tr("&Export Results"));
        m_exportCsvAct->setText(tr("Export as &CSV..."));
        m_exportHtmlAct->setText(tr("Export as &HTML Report..."));
        m_exportXmlAct->setText(tr("Export as &XML..."));
        m_exportJsonAct->setText(tr("Export as &JSON..."));
        m_exitAct->setText(tr("E&xit"));

        m_viewMenu->setTitle(tr("&View"));
        m_expandAllAct->setText(tr("&Expand All"));
        m_collapseAllAct->setText(tr("&Collapse All"));
        m_clearResultsAct->setText(tr("Clear &Results"));

        m_settingsMenu->setTitle(tr("&Extras"));
        m_optionsAct->setText(tr("&Options..."));
        m_helpAboutAct->setText(tr("&Help and About..."));
    }
}

void MainWindow::setupToolBar()
{
    m_toolBar = addToolBar(tr("Main Toolbar"));
    m_toolBar->setMovable(false);
    m_toolBar->setFloatable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
#ifndef Q_OS_WIN
    m_toolBar->setContentsMargins(6, 4, 6, 4);
    if (QLayout *lay = m_toolBar->layout())
        lay->setSpacing(6);
#endif

    // Scan / Stop toggle + Pause + Continuous toggle
    m_toolBar->addAction(m_scanAction);
    m_toolBar->addAction(m_pauseAction);
    m_toolBar->addAction(m_continuousAction);

    // IP Range selector with leading network icon (populated by onAutoDetectIpClicked())
    m_ipRangeCombo = new QComboBox(this);
    m_ipRangeCombo->setEditable(true);
    m_ipRangeCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_ipRangeCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    if (m_ipRangeCombo->lineEdit()) {
        connect(m_ipRangeCombo->lineEdit(), &QLineEdit::returnPressed, this, [this]() {
            if (!m_scanner.isScanning())
                onScanClicked();
        });
    }
    updateIpRangeWidth();
    connect(m_ipRangeCombo, &QComboBox::currentTextChanged, this, [this](const QString &) {
        updateIpRangeWidth();
        updateToolbarOverflow();
    });
    m_ipRangeAction = m_toolBar->addWidget(m_ipRangeCombo);

    // Live search filter
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("Search (IP, IPv6, Name, MAC, Vendor)..."));
    m_searchEdit->setFixedWidth(200);
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    m_searchAction = m_toolBar->addWidget(m_searchEdit);

    // Filter dropdown with icons
    m_statusFilterCombo = new QComboBox(this);
    m_statusFilterCombo->addItem(AppIcons::eye(), tr("Show All"));
    m_statusFilterCombo->addItem(AppIcons::hostAlive(), tr("Alive Only"));
    m_statusFilterCombo->addItem(AppIcons::hostDead(), tr("Dead Only"));
    m_statusFilterCombo->setCurrentIndex(int(HostFilterProxy::ShowAll));
    m_resultsProxy->setStatusFilter(HostFilterProxy::ShowAll);
    connect(m_statusFilterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onFilterStatusChanged);
    m_statusFilterAction = m_toolBar->addWidget(m_statusFilterCombo);

    // Hamburger / Overflow menu button (shown only when items overflow)
    m_overflowMenu = new OverflowMenu(this);
    connect(m_overflowMenu, &QMenu::aboutToShow, this, &MainWindow::populateOverflowMenu);

    m_hamburgerBtn = new QToolButton(this);
    m_hamburgerBtn->setIcon(AppIcons::hamburger());
    m_hamburgerBtn->setText(tr("More"));
    m_hamburgerBtn->setToolTip(tr("Additional toolbar controls and actions"));
    m_hamburgerBtn->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_hamburgerBtn->setPopupMode(QToolButton::InstantPopup);
    m_hamburgerBtn->setMenu(m_overflowMenu);
    m_hamburgerAction = m_toolBar->addWidget(m_hamburgerBtn);

    // Recompute overflow from the toolbar's real geometry (resize, style/font/theme changes)
    m_toolBar->installEventFilter(this);
}

void MainWindow::updateAccessibleTexts()
{
    if (m_toolBar) {
        m_toolBar->setAccessibleName(tr("Main Toolbar"));
        if (QWidget *scanBtn = m_toolBar->widgetForAction(m_scanAction)) {
            scanBtn->setAccessibleName(m_scanner.isScanning() ? tr("Stop") : tr("Scan"));
            scanBtn->setAccessibleDescription(tr("Start or stop scanning the specified IP range (Ctrl+Enter)"));
        }
        if (QWidget *pauseBtn = m_toolBar->widgetForAction(m_pauseAction)) {
            pauseBtn->setAccessibleName(m_scanner.isPaused() ? tr("Resume") : tr("Pause"));
            pauseBtn->setAccessibleDescription(tr("Pause or resume the active network scan"));
        }
        if (QWidget *contBtn = m_toolBar->widgetForAction(m_continuousAction)) {
            contBtn->setAccessibleName(tr("Continuous"));
            contBtn->setAccessibleDescription(tr("Continuously repeat the scan until paused or stopped"));
        }
    }
    if (m_ipRangeCombo) {
        m_ipRangeCombo->setAccessibleName(tr("IP Address Range"));
        m_ipRangeCombo->setAccessibleDescription(tr("Enter one or more IPv4 ranges or CIDR subnets to scan"));
        m_ipRangeCombo->setToolTip(tr("IP address range to scan (e.g. 192.168.1.1-254 or 192.168.1.0/24)"));
        if (m_ipRangeCombo->lineEdit()) {
            m_ipRangeCombo->lineEdit()->setAccessibleName(tr("IP Address Range"));
            m_ipRangeCombo->lineEdit()->setPlaceholderText(tr("IP Range (e.g. 192.168.1.1-254)"));
        }
    }
    if (m_searchEdit) {
        m_searchEdit->setAccessibleName(tr("Search Hosts"));
        m_searchEdit->setAccessibleDescription(tr("Filter results by IP, IPv6, name, MAC, vendor, or comment"));
        m_searchEdit->setToolTip(tr("Filter results by IP, IPv6, name, MAC, vendor, or comment (Ctrl+F)"));
    }
    if (m_statusFilterCombo) {
        m_statusFilterCombo->setAccessibleName(tr("Host Status Filter"));
        m_statusFilterCombo->setAccessibleDescription(tr("Filter displayed hosts by status"));
        m_statusFilterCombo->setToolTip(tr("Filter displayed hosts by status"));
    }
    if (m_hamburgerBtn) {
        m_hamburgerBtn->setAccessibleName(tr("More"));
        m_hamburgerBtn->setAccessibleDescription(tr("Additional toolbar controls and actions"));
    }
    if (m_resultsTree) {
        m_resultsTree->setAccessibleName(tr("Results"));
        m_resultsTree->setAccessibleDescription(tr("Scanned network hosts, open ports, and shared folders"));
    }
    if (m_favoritesTree) {
        m_favoritesTree->setAccessibleName(tr("Favorites"));
        m_favoritesTree->setAccessibleDescription(tr("Saved favorite network hosts"));
    }
    if (m_statusLabel)
        m_statusLabel->setAccessibleName(tr("Scan Status"));
    if (m_countsLabel)
        m_countsLabel->setAccessibleName(tr("Host Statistics"));
    if (m_progressBar)
        m_progressBar->setAccessibleName(tr("Scan Progress"));
}

void MainWindow::retranslateUi()
{
    setWindowTitle(tr("OpenIPScanner"));

    if (m_scanner.isScanning()) {
        m_scanAction->setText(tr("Stop"));
        m_pauseAction->setText(m_scanner.isPaused() ? tr("&Resume") : tr("&Pause"));
    } else {
        m_scanAction->setText(tr("&Scan"));
        m_pauseAction->setText(tr("&Pause"));
    }
    if (m_continuousAction) {
        m_continuousAction->setText(tr("&Continuous"));
        m_continuousAction->setToolTip(tr("Continuously repeat the scan until paused or stopped"));
    }

    setupMenuBar();

    if (m_toolBar)
        m_toolBar->setWindowTitle(tr("Main Toolbar"));
    if (m_searchEdit)
        m_searchEdit->setPlaceholderText(tr("Search (IP, IPv6, Name, MAC, Vendor)..."));
    if (m_statusFilterCombo) {
        m_statusFilterCombo->setItemText(0, tr("Show All"));
        m_statusFilterCombo->setItemText(1, tr("Alive Only"));
        m_statusFilterCombo->setItemText(2, tr("Dead Only"));
    }
    if (m_hamburgerBtn) {
        m_hamburgerBtn->setText(tr("More"));
        m_hamburgerBtn->setToolTip(tr("Additional toolbar controls and actions"));
    }

    updateAccessibleTexts();
    updateIpRangeWidth();
    updateToolbarOverflow();

    if (m_resultsModel)
        m_resultsModel->retranslate();
    if (m_favoritesModel)
        m_favoritesModel->retranslate();

    updateCounters();
    if (m_favoritesModel && m_tabs)
        m_tabs->setTabText(1, tr("Favorites (%1)").arg(m_favoritesModel->hostCount()));
    if (m_statusLabel && !m_scanner.isScanning())
        m_statusLabel->setText(tr("Ready"));
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateToolbarOverflow();
    if (m_resultsTree)
        m_resultsTree->doItemsLayout();
    if (m_favoritesTree)
        m_favoritesTree->doItemsLayout();
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && !isMinimized() && m_notifier) {
        m_notifier->onWindowRestored();
    } else if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        updateHamburgerIndicator();
    }
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    updateToolbarOverflow();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_toolBar) {
        switch (event->type()) {
        case QEvent::Resize:
            updateToolbarOverflow();
            break;
        case QEvent::StyleChange:
        case QEvent::FontChange:
            // Widget size hints only settle after the new style is applied
            QTimer::singleShot(0, this, [this]() {
                updateIpRangeWidth();
                updateToolbarOverflow();
            });
            break;
        default:
            break;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::updateIpRangeWidth()
{
    if (!m_ipRangeCombo)
        return;

    const QFontMetrics fm = m_ipRangeCombo->fontMetrics();

    // Editable combo overhead: leading icon + padding + drop-down arrow + cursor room
    const int overhead = 76;

    // Fixed size accommodates standard two-subnet text with leading network icon cleanly
    const int fixedW = qMax(340, fm.horizontalAdvance(QStringLiteral("192.168.178.1-254, 192.168.179.1-254")) + overhead + 36);

    if (m_ipRangeCombo->minimumWidth() != fixedW || m_ipRangeCombo->maximumWidth() != fixedW) {
        m_ipRangeCombo->setFixedWidth(fixedW);
    }

    if (m_ipRangeCombo->lineEdit() && !m_ipRangeCombo->lineEdit()->hasFocus()) {
        m_ipRangeCombo->lineEdit()->setCursorPosition(0);
    }
}

void MainWindow::updateToolbarOverflow()
{
    if (!m_toolBar || !m_hamburgerAction)
        return;

    QLayout *lay = m_toolBar->layout();
    const int spacing = lay ? qMax(0, lay->spacing()) : 6;
    const QMargins lm = lay ? lay->contentsMargins() : QMargins(6, 0, 6, 0);

    // Real width a toolbar item occupies (measured from its widget, clamped to its min/max bounds)
    auto itemW = [this, spacing](QAction *a) -> int {
        if (!a)
            return 0;
        QWidget *w = m_toolBar->widgetForAction(a);
        if (!w)
            return 0;
        int hint = w->sizeHint().width();
        if (w->maximumWidth() < QWIDGETSIZE_MAX)
            hint = qMin(hint, w->maximumWidth());
        if (w->minimumWidth() > 0)
            hint = qMax(hint, w->minimumWidth());
        if (a == m_scanAction || a == m_pauseAction) {
            const QFontMetrics fm = w->fontMetrics();
            const QString s1 = (a == m_scanAction) ? tr("&Scan") : tr("&Pause");
            const QString s2 = (a == m_scanAction) ? tr("Stop") : tr("&Resume");
            const int curTextW = fm.horizontalAdvance(a->text().remove(QLatin1Char('&')));
            const int maxTextW = qMax(fm.horizontalAdvance(QString(s1).remove(QLatin1Char('&'))),
                                      fm.horizontalAdvance(QString(s2).remove(QLatin1Char('&'))));
            hint += qMax(0, maxTextW - curTextW);
        }
        return hint + spacing;
    };

    const int fixedW = lm.left() + lm.right() + 4
                     + itemW(m_scanAction)
                     + itemW(m_ipRangeAction);

    const int hamburgerW = itemW(m_hamburgerAction);

    // Collapsible groups, listed in the order they collapse (least important first)
    struct Group { QList<QAction *> actions; int width = 0; bool show = true; };
    Group filter{{m_statusFilterAction}};
    Group search{{m_searchAction}};
    Group continuous{{m_continuousAction}};
    Group pause{{m_pauseAction}};
    Group *order[] = {&filter, &search, &continuous, &pause};
    for (Group *g : order) {
        for (QAction *a : g->actions)
            g->width += itemW(a);
    }

    auto required = [&](bool needHamburger) {
        int w = fixedW + (needHamburger ? hamburgerW : 0);
        for (Group *g : order) {
            if (g->show)
                w += g->width;
        }
        return w;
    };

    const int availW = m_toolBar->width() > 0 ? m_toolBar->width() : width();

    // Check if everything fits without the hamburger button first
    bool anyOverflow = false;
    if (required(false) > availW) {
        anyOverflow = true;
        for (Group *g : order) {
            g->show = false;
            if (required(true) <= availW)
                break;
        }
    }

    for (Group *g : order) {
        for (QAction *a : g->actions) {
            if (a)
                a->setVisible(g->show);
        }
    }
    if (m_pauseAction && m_pauseAction->isVisible())
        m_pauseAction->setEnabled(m_scanner.isScanning());

    // Show the hamburger button if and only if there is at least one item collapsed into it
    m_hamburgerAction->setVisible(anyOverflow);
    if (m_hamburgerBtn)
        m_hamburgerBtn->setVisible(anyOverflow);
    updateHamburgerIndicator();

    // Never allow the window to become narrower than the essential toolbar (Scan, range, hamburger),
    // otherwise Qt would push the hamburger into its own hidden extension area.
    if (isVisible() && m_toolBar->width() > 0) {
        const int chrome = qMax(0, width() - m_toolBar->width());
        const int minW = fixedW + hamburgerW + chrome;
        if (minimumWidth() != minW)
            setMinimumWidth(minW);
    }
}

void MainWindow::updateHamburgerIndicator()
{
    if (!m_hamburgerBtn)
        return;
    const bool contInOverflow = m_continuousAction
        && !m_continuousAction->isVisible()
        && m_continuousAction->isChecked();
    m_hamburgerBtn->setIcon(contInOverflow
        ? AppIcons::hamburgerActive(resolveUiAccentColor(palette()))
        : AppIcons::hamburger());
}

void MainWindow::populateOverflowMenu()
{
    if (!m_overflowMenu)
        return;

    m_overflowMenu->clear();

    bool hasOverflowItems = false;
    auto addSeparatorIfNeeded = [this, &hasOverflowItems]() {
        if (hasOverflowItems) {
            m_overflowMenu->addSeparator();
            hasOverflowItems = false;
        }
    };

    // 1. Pause / Resume (if hidden from toolbar)
    if (m_pauseAction && !m_pauseAction->isVisible()) {
        QAction *act = m_overflowMenu->addAction(m_pauseAction->icon(), m_pauseAction->text(), this, &MainWindow::onPauseClicked);
        act->setEnabled(m_scanner.isScanning());
        act->setToolTip(m_pauseAction->toolTip());
        connect(m_pauseAction, &QAction::changed, act, [this, act]() {
            act->setIcon(m_pauseAction->icon());
            act->setText(m_pauseAction->text());
            act->setEnabled(m_scanner.isScanning());
            act->setToolTip(m_pauseAction->toolTip());
        });
        hasOverflowItems = true;
    }

    // 2. Continuous toggle (if hidden from toolbar)
    if (m_continuousAction && !m_continuousAction->isVisible()) {
        QAction *act = m_overflowMenu->addAction(m_continuousAction->icon(), m_continuousAction->text());
        act->setCheckable(true);
        act->setChecked(m_continuousAction->isChecked());
        act->setToolTip(m_continuousAction->toolTip());
        connect(act, &QAction::toggled, m_continuousAction, &QAction::setChecked);
        connect(m_continuousAction, &QAction::toggled, act, &QAction::setChecked);
        hasOverflowItems = true;
    }

    // 2. Search box (if hidden from toolbar) - identical placeholder and behavior
    if (m_searchAction && !m_searchAction->isVisible()) {
        addSeparatorIfNeeded();
        auto *searchWidgetAct = new QWidgetAction(m_overflowMenu);
        auto *container = new QWidget(m_overflowMenu);
        auto *layout = new QHBoxLayout(container);
        layout->setContentsMargins(8, 4, 8, 4);

        auto *popupSearch = new QLineEdit(container);
        popupSearch->setPlaceholderText(m_searchEdit->placeholderText());
        popupSearch->setClearButtonEnabled(true);
        popupSearch->setMinimumWidth(220);
        popupSearch->setText(m_searchEdit->text());
        connect(popupSearch, &QLineEdit::textChanged, m_searchEdit, &QLineEdit::setText);

        layout->addWidget(popupSearch);
        searchWidgetAct->setDefaultWidget(container);
        m_overflowMenu->addAction(searchWidgetAct);
        hasOverflowItems = true;
    }

    // 3. Status Filter (if hidden from toolbar) - identical icons and item texts ("Show All", "Alive Only", "Dead Only")
    if (m_statusFilterAction && !m_statusFilterAction->isVisible()) {
        addSeparatorIfNeeded();
        qDeleteAll(m_overflowMenu->findChildren<QActionGroup *>());
        auto *filterGroup = new QActionGroup(m_overflowMenu);
        filterGroup->setExclusive(true);

        const int curFilter = m_statusFilterCombo->currentIndex();
        for (int i = 0; i < m_statusFilterCombo->count(); ++i) {
            QAction *act = m_overflowMenu->addAction(
                m_statusFilterCombo->itemIcon(i),
                m_statusFilterCombo->itemText(i));
            act->setCheckable(true);
            act->setChecked(curFilter == i);
            filterGroup->addAction(act);
            connect(act, &QAction::triggered, this, [this, i]() {
                m_statusFilterCombo->setCurrentIndex(i);
            });
        }
        hasOverflowItems = true;
    }
}

void MainWindow::setupStatusBar()
{
#ifndef Q_OS_WIN
    statusBar()->setContentsMargins(8, 3, 8, 3);
#endif
    m_statusLabel = new QLabel(tr("Ready"), this);
    statusBar()->addWidget(m_statusLabel, 1);

    m_countsLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_countsLabel);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setMaximumWidth(180);
    m_progressBar->setVisible(false);
    statusBar()->addPermanentWidget(m_progressBar);

    updateCounters();
}

QTreeView *MainWindow::currentTreeView() const
{
    return (m_tabs->currentIndex() == 1) ? m_favoritesTree : m_resultsTree;
}

HostInfo MainWindow::selectedHost(QModelIndex *outIndex) const
{
    QTreeView *tree = currentTreeView();
    const QModelIndex proxyIdx = tree->currentIndex();
    if (!proxyIdx.isValid())
        return HostInfo();

    auto *proxy = qobject_cast<const HostFilterProxy *>(tree->model());
    if (!proxy)
        return HostInfo();

    const QModelIndex srcIdx = proxy->mapToSource(proxyIdx);
    auto *model = qobject_cast<const ResultsModel *>(proxy->sourceModel());
    if (!model)
        return HostInfo();

    if (outIndex)
        *outIndex = srcIdx;

    return model->hostAt(srcIdx);
}

void MainWindow::updateCounters()
{
    const int total = m_resultsModel->hostCount();
    const int alive = m_resultsModel->aliveCount();
    const int dead = total - alive;
    m_countsLabel->setText(tr("Total: %1 | Alive: %2 | Dead: %3").arg(total).arg(alive).arg(dead));
    const QString tabTitle = tr("Results (%1)").arg(alive);
    if (m_tabs->tabText(0) != tabTitle)
        m_tabs->setTabText(0, tabTitle);
}

void MainWindow::populateCachedResults()
{
    QVector<HostInfo> cached = CommentStore::instance().cachedHosts();
    for (HostInfo &h : cached) {
        enrichHostMetadata(h);
    }
    m_resultsModel->setHosts(cached);
    updateCounters();
}

void MainWindow::saveCachedResults()
{
    if (!m_resultsModel)
        return;
    if (m_options.persistScanResults)
        CommentStore::instance().setCachedHosts(m_resultsModel->allHosts());
    else
        CommentStore::instance().clearCachedHosts();
}

void MainWindow::populateFavoritesTab()
{
    QVector<HostInfo> favs = CommentStore::instance().favorites();
    for (HostInfo &h : favs) {
        enrichHostMetadata(h);
    }
    m_favoritesModel->setHosts(favs);
    m_tabs->setTabText(1, tr("Favorites (%1)").arg(favs.size()));
}

void MainWindow::onAutoDetectIpClicked()
{
    const QStringList individualRanges = NetworkInfo::allActiveScanRanges();
    const QString combinedRange = individualRanges.isEmpty()
        ? QStringLiteral("192.168.1.1-254")
        : individualRanges.join(QStringLiteral(", "));

    int idx = m_ipRangeCombo->findText(combinedRange);
    if (idx == -1) {
        m_ipRangeCombo->insertItem(0, AppIcons::network(), combinedRange);
        idx = 0;
    }
    if (individualRanges.size() > 1) {
        for (const QString &r : individualRanges) {
            if (m_ipRangeCombo->findText(r) == -1)
                m_ipRangeCombo->addItem(AppIcons::network(), r);
        }
    }
    m_ipRangeCombo->setCurrentIndex(idx);
    m_ipRangeCombo->setEditText(combinedRange);
    updateIpRangeWidth();
    updateToolbarOverflow();
    if (m_ipRangeCombo->lineEdit())
        m_ipRangeCombo->lineEdit()->setCursorPosition(0);
    m_statusLabel->setText(
        individualRanges.size() > 1
            ? tr("Detected %1 active subnets: %2").arg(individualRanges.size()).arg(combinedRange)
            : tr("Subnet detected: %1").arg(combinedRange));
}

void MainWindow::onScanClicked()
{
    if (m_scanner.isScanning()) {
        onStopClicked();
        return;
    }

    const QString rangeText = m_ipRangeCombo->currentText().trimmed();
    const QVector<IpRange> ranges = IpRange::parseMultiple(rangeText);
    if (ranges.isEmpty()) {
        QMessageBox::warning(this, tr("Invalid IP Range"), tr("Please enter a valid IP address range (e.g. 192.168.1.1-254 or 192.168.1.0/24)."));
        return;
    }

    if (m_ipRangeCombo->findText(rangeText) == -1) {
        m_ipRangeCombo->insertItem(0, AppIcons::network(), rangeText);
        while (m_ipRangeCombo->count() > 12)
            m_ipRangeCombo->removeItem(m_ipRangeCombo->count() - 1);
        m_ipRangeCombo->setCurrentIndex(0);
    }

    m_scanAction->setText(tr("Stop"));
    m_scanAction->setIcon(AppIcons::stop());
    m_pauseAction->setText(tr("&Pause"));
    m_pauseAction->setIcon(AppIcons::pause());
    m_pauseAction->setEnabled(true);
    updateAccessibleTexts();
    updateToolbarOverflow();

    m_progressUiTimer.invalidate();
    m_progressBar->setValue(0);
    m_progressBar->setVisible(true);

    if (m_notifier)
        m_notifier->onScanRangeStarted(rangeText);
    m_scanner.startScan(ranges, m_options);

    const bool scanning = m_scanner.isScanning();
    if (m_pauseAction->isVisible())
        m_pauseAction->setEnabled(scanning);
    if (m_filePauseAction)
        m_filePauseAction->setEnabled(scanning);
}

void MainWindow::onPauseClicked()
{
    if (m_scanner.isPaused())
        m_scanner.resumeScan();
    else
        m_scanner.pauseScan();
}

void MainWindow::onStopClicked()
{
    m_scanner.stopScan();
}

void MainWindow::onContinuousToggled(bool enabled)
{
    m_scanner.setContinuous(enabled);
    if (m_fileContinuousAction && m_fileContinuousAction->isChecked() != enabled)
        m_fileContinuousAction->setChecked(enabled);
    updateHamburgerIndicator();
    updateAccessibleTexts();
}

void MainWindow::onScanStarted(int totalHosts)
{
    if (m_pauseAction->isVisible())
        m_pauseAction->setEnabled(true);
    if (m_filePauseAction)
        m_filePauseAction->setEnabled(true);
    if (m_scanner.isContinuous() && m_scanner.cycleCount() > 1) {
        m_statusLabel->setText(tr("Continuous scan (Pass %1): scanning %2 hosts...")
            .arg(m_scanner.cycleCount())
            .arg(totalHosts));
    } else {
        m_statusLabel->setText(tr("Scanning %1 hosts...").arg(totalHosts));
    }
    m_progressBar->setMaximum(totalHosts);
    m_progressBar->setValue(0);
}

void MainWindow::onHostDiscovered(const HostInfo &host)
{
    if (host.status != HostStatus::Alive && !m_resultsModel->containsHost(host.ip))
        return;

    HostInfo enriched = host;
    enrichHostMetadata(enriched);
    m_resultsModel->addOrUpdateHost(enriched);
    updateCounters();

    if (m_notifier)
        m_notifier->onHostDiscovered(enriched, isMinimized());

    if (CommentStore::instance().isFavorite(enriched.ip)) {
        const int row = m_resultsModel->rowForIp(enriched.ip);
        const HostInfo merged = (row >= 0) ? m_resultsModel->hostAt(m_resultsModel->index(row, 0)) : enriched;
        CommentStore::instance().saveFavoriteHost(merged, false);
        m_favoritesModel->addOrUpdateHost(merged);
    }
}

void MainWindow::onProgressChanged(int scanned, int total)
{
    if (scanned < total && m_progressUiTimer.isValid() && m_progressUiTimer.elapsed() < 50)
        return;
    m_progressUiTimer.restart();

    m_progressBar->setValue(scanned);
    if (!m_scanner.isPaused()) {
        const int pct = total > 0 ? (scanned * 100 / total) : 0;
        if (m_scanner.isContinuous() && m_scanner.cycleCount() > 1) {
            m_statusLabel->setText(tr("Continuous scan (Pass %1): %2 of %3 (%4%)")
                .arg(m_scanner.cycleCount())
                .arg(scanned)
                .arg(total)
                .arg(pct));
        } else {
            m_statusLabel->setText(tr("Scanning: %1 of %2 (%3%)")
                .arg(scanned)
                .arg(total)
                .arg(pct));
        }
    }
}

void MainWindow::onScanCycleCompleted(int cycle)
{
    if (m_notifier)
        m_notifier->onInitialPassCompleted(m_resultsModel->allHosts());
    updateCounters();
    saveCachedResults();
    if (m_scanner.isContinuous() && !m_scanner.isPaused()) {
        m_statusLabel->setText(tr("Continuous scan: Pass %1 complete (%2 alive). Next pass starting...")
            .arg(cycle)
            .arg(m_resultsModel->aliveCount()));
    }
}

void MainWindow::onScanFinished()
{
    m_scanAction->setText(tr("&Scan"));
    m_scanAction->setIcon(AppIcons::play());
    m_pauseAction->setText(tr("&Pause"));
    m_pauseAction->setIcon(AppIcons::pause());
    m_pauseAction->setEnabled(false);
    if (m_filePauseAction)
        m_filePauseAction->setEnabled(false);
    m_progressBar->setVisible(false);
    updateAccessibleTexts();
    updateToolbarOverflow();

    if (m_notifier)
        m_notifier->onInitialPassCompleted(m_resultsModel->allHosts());
    updateCounters();
    saveCachedResults();
    m_statusLabel->setText(tr("Scan complete. %1 hosts alive.").arg(m_resultsModel->aliveCount()));
}

void MainWindow::onScanPaused()
{
    m_pauseAction->setText(tr("&Resume"));
    m_pauseAction->setIcon(AppIcons::play());
    updateAccessibleTexts();
    updateToolbarOverflow();
    m_statusLabel->setText(tr("Scan paused"));
}

void MainWindow::onScanResumed()
{
    m_pauseAction->setText(tr("&Pause"));
    m_pauseAction->setIcon(AppIcons::pause());
    updateAccessibleTexts();
    updateToolbarOverflow();
    m_statusLabel->setText(tr("Scan resumed"));
}

void MainWindow::onScanStopped()
{
    m_scanAction->setText(tr("&Scan"));
    m_scanAction->setIcon(AppIcons::play());
    m_pauseAction->setText(tr("&Pause"));
    m_pauseAction->setIcon(AppIcons::pause());
    m_pauseAction->setEnabled(false);
    if (m_filePauseAction)
        m_filePauseAction->setEnabled(false);
    m_progressBar->setVisible(false);
    updateAccessibleTexts();
    updateToolbarOverflow();

    updateCounters();
    saveCachedResults();
    m_statusLabel->setText(tr("Scan stopped"));
}

void MainWindow::onSearchTextChanged(const QString &text)
{
    m_resultsProxy->setSearchText(text);
    m_favoritesProxy->setSearchText(text);
}

void MainWindow::onFilterStatusChanged(int index)
{
    const auto filter = static_cast<HostFilterProxy::StatusFilter>(index);
    m_resultsProxy->setStatusFilter(filter);
    m_favoritesProxy->setStatusFilter(filter);
}

void MainWindow::onExpandAll()
{
    currentTreeView()->expandAll();
}

void MainWindow::onCollapseAll()
{
    currentTreeView()->collapseAll();
}

void MainWindow::onClearResults()
{
    m_resultsModel->clear();
    CommentStore::instance().clearCachedHosts();
    if (m_notifier)
        m_notifier->onResultsCleared();
    updateCounters();
    m_statusLabel->setText(tr("Results cleared"));
}

void MainWindow::onOptionsClicked()
{
    SettingsDialog dlg(m_options, Launcher::loadClientPreferences(), this);
    if (dlg.exec() == QDialog::Accepted) {
        m_options = dlg.options();
        QSettings settings;
        m_options.save(settings);
        dlg.remoteClientPreferences().save(settings);
        settings.sync();
        if (m_notifier)
            m_notifier->setEnabled(m_options.enableNotifications);
        if (!m_options.persistScanResults)
            CommentStore::instance().clearCachedHosts();
    }
}

void MainWindow::onAboutClicked()
{
    SettingsDialog::showHelpAndAboutDialog(this);
}

static QVector<HostInfo> collectFilteredHosts(const HostFilterProxy *proxy, const ResultsModel *model)
{
    QVector<HostInfo> out;
    if (!proxy || !model)
        return out;
    const int rows = proxy->rowCount();
    out.reserve(rows);
    for (int r = 0; r < rows; ++r) {
        const QModelIndex srcIdx = proxy->mapToSource(proxy->index(r, 0));
        out.append(model->hostAt(srcIdx));
    }
    return out;
}

void MainWindow::exportResults(const QString &dialogTitle, const QString &defaultFileName,
                               const QString &fileFilter, ExportFunction exporter)
{
    const QString filePath = QFileDialog::getSaveFileName(this, dialogTitle, defaultFileName, fileFilter);
    if (filePath.isEmpty())
        return;

    if (exporter(filePath, collectFilteredHosts(m_resultsProxy, m_resultsModel)))
        m_statusLabel->setText(tr("Exported to %1").arg(filePath));
    else
        QMessageBox::warning(this, tr("Export Error"), tr("Failed to write export file:\n%1").arg(filePath));
}

void MainWindow::onExportCsv()
{
    exportResults(tr("Export CSV"), QStringLiteral("scan_results.csv"), tr("CSV Files (*.csv)"), &Exporter::exportCsv);
}

void MainWindow::onExportHtml()
{
    exportResults(tr("Export HTML Report"), QStringLiteral("scan_report.html"), tr("HTML Files (*.html *.htm)"), &Exporter::exportHtml);
}

void MainWindow::onExportXml()
{
    exportResults(tr("Export XML"), QStringLiteral("scan_results.xml"), tr("XML Files (*.xml)"), &Exporter::exportXml);
}

void MainWindow::onExportJson()
{
    exportResults(tr("Export JSON"), QStringLiteral("scan_results.json"), tr("JSON Files (*.json)"), &Exporter::exportJson);
}

void MainWindow::onLoadRanges()
{
    const QString f = QFileDialog::getOpenFileName(this, tr("Load IP Ranges from file"), QString(), tr("Text files (*.txt *.csv)"));
    if (f.isEmpty())
        return;

    QFile file(f);
    if (file.size() > 4 * 1024 * 1024) {
        QMessageBox::warning(this, tr("File Too Large"), tr("Selected file exceeds the 4 MB maximum size limit."));
        return;
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Error"), tr("Failed to open IP ranges file:\n%1").arg(f));
        return;
    }

    const QString content = QString::fromUtf8(file.read(4 * 1024 * 1024));
    const QVector<IpRange> ranges = IpRange::parseMultiple(content);
    if (ranges.isEmpty()) {
        QMessageBox::warning(this, tr("Invalid IP Range"), tr("No valid IP ranges were found in the selected file."));
        return;
    }

    QStringList strList;
    const int maxRanges = qMin<int>(ranges.size(), 256);
    strList.reserve(maxRanges);
    for (int i = 0; i < maxRanges; ++i)
        strList << ranges.at(i).toString();
    m_ipRangeCombo->setEditText(strList.join(QLatin1String(", ")));
    updateIpRangeWidth();
    updateToolbarOverflow();
    if (m_ipRangeCombo->lineEdit())
        m_ipRangeCombo->lineEdit()->setCursorPosition(0);
    m_statusLabel->setText(tr("Loaded %1 ranges from file").arg(maxRanges));
}

void MainWindow::onTreeDoubleClicked(const QModelIndex &proxyIndex)
{
    QTreeView *tree = currentTreeView();
    auto *proxy = qobject_cast<HostFilterProxy *>(tree->model());
    if (!proxy)
        return;
    const QModelIndex srcIdx = proxy->mapToSource(proxyIndex);

    const int itemType = srcIdx.data(ResultsModel::ItemTypeRole).toInt();
    const HostInfo host = srcIdx.data(ResultsModel::HostInfoRole).value<HostInfo>();
    if (host.ip == 0)
        return;

    // Double-clicked on a service
    if (itemType == static_cast<int>(ModelItemType::Service)) {
        const quint16 port = quint16(srcIdx.data(ResultsModel::ServicePortRole).toInt());
        switch (port) {
        case 80: case 8080: Launcher::openHttp(host.ip, port); return;
        case 443: case 8443: Launcher::openHttps(host.ip, port); return;
        case 21: Launcher::openFtp(host.ip, port); return;
        case 139: case 445: Launcher::exploreShares(host.ip); return;
        case 631: Launcher::openHttp(host.ip, port); return;
        case 3389:
            if (!Launcher::launchRdp(host.ip, port))
                QMessageBox::warning(this, tr("Remote Desktop (RDP)"), tr("No compatible RDP client was found on this system."));
            return;
        case 22:
            if (!Launcher::launchSsh(host.ip, port, host.netbiosUser))
                QMessageBox::warning(this, tr("SSH"), tr("No compatible SSH client or terminal was found on this system."));
            return;
        case 23:
            if (!Launcher::launchTelnet(host.ip, port))
                QMessageBox::warning(this, tr("Telnet"), tr("No compatible Telnet client or terminal was found on this system."));
            return;
        case 5900:
            if (!Launcher::launchVnc(host.ip, port))
                QMessageBox::warning(this, tr("VNC"), tr("No compatible VNC viewer was found on this system."));
            return;
        default: break;
        }
    }

    // ShareGroup button rows handle single-click on individual chips directly
    if (itemType == static_cast<int>(ModelItemType::ShareGroup))
        return;

    // Double-clicked on a legacy single share row
    if (itemType == static_cast<int>(ModelItemType::Share)) {
        const QString shareName = srcIdx.data(ResultsModel::ShareNameRole).toString();
        Launcher::exploreShares(host.ip, shareName);
        return;
    }

    // Double-clicked on a host row: toggle expand/collapse of its child items
    const QModelIndex rootProxyIdx = proxyIndex.siblingAtColumn(0);
    if (proxy->hasChildren(rootProxyIdx))
        tree->setExpanded(rootProxyIdx, !tree->isExpanded(rootProxyIdx));
}

void MainWindow::onShareButtonClicked(const HostInfo &host, const ShareInfo &share)
{
    if (host.ip == 0)
        return;
    if (Launcher::openShare(host.ip, share))
        return;

    if (share.protocol.compare(QLatin1String("NFS"), Qt::CaseInsensitive) == 0) {
        const QString exportSpec = QStringLiteral("%1:%2").arg(host.ipString(), share.name);
        QApplication::clipboard()->setText(exportSpec);
        if (m_statusLabel)
            m_statusLabel->setText(tr("Copied NFS export path to clipboard: %1").arg(exportSpec));
    }
}

void MainWindow::onTreeContextMenu(const QPoint &pos)
{
    QTreeView *tree = currentTreeView();
    if (!tree)
        return;

    QModelIndex proxyIdx = tree->indexAt(pos);
    QPoint popupPos = tree->viewport()->mapToGlobal(pos);
    if (proxyIdx.isValid()) {
        tree->setCurrentIndex(proxyIdx);
    } else {
        proxyIdx = tree->currentIndex();
        if (!proxyIdx.isValid())
            return;
        const QRect itemRect = tree->visualRect(proxyIdx);
        popupPos = tree->viewport()->mapToGlobal(itemRect.isValid() ? itemRect.center() : tree->viewport()->rect().center());
    }

    QModelIndex srcIdx;
    const HostInfo host = selectedHost(&srcIdx);
    if (host.ip == 0)
        return;

    QMenu menu(this);

    const QModelIndex hostIdx = srcIdx.parent().isValid() ? srcIdx.parent() : srcIdx;
    auto addCopyColumnAction = [this, &hostIdx](QMenu *copyMenu, const QIcon &icon, const QString &title, int column) {
        const QString text = hostIdx.siblingAtColumn(column).data(Qt::DisplayRole).toString();
        QAction *act = copyMenu->addAction(icon, title, this, [text]() {
            if (!text.isEmpty())
                QApplication::clipboard()->setText(text);
        });
        act->setEnabled(!text.isEmpty());
    };

    // Copy & Tools (Top category)
    auto *copyMenu = menu.addMenu(AppIcons::copy(), tr("&Copy"));
    const QIcon statusIcon = host.isLocalMachine
        ? AppIcons::hostLocal()
        : (host.isPrinter()
            ? (host.status == HostStatus::Alive ? AppIcons::hostPrinterAlive() : AppIcons::hostPrinterDead())
            : (host.status == HostStatus::Alive ? AppIcons::hostAlive() : AppIcons::hostDead()));
    addCopyColumnAction(copyMenu, statusIcon, tr("Copy &Status"), ResultsModel::ColStatus);
    addCopyColumnAction(copyMenu, AppIcons::info(), tr("Copy &Name"), ResultsModel::ColName);
    addCopyColumnAction(copyMenu, AppIcons::hostLocal(), tr("Copy &IP"), ResultsModel::ColIp);
    addCopyColumnAction(copyMenu, AppIcons::router(), tr("Copy &Manufacturer"), ResultsModel::ColManufacturer);
    addCopyColumnAction(copyMenu, AppIcons::network(), tr("Copy &MAC Address"), ResultsModel::ColMac);
    addCopyColumnAction(copyMenu, AppIcons::hostLocal(), tr("Copy IPv&6 Address"), ResultsModel::ColIpv6);
    addCopyColumnAction(copyMenu, AppIcons::comment(), tr("Copy &Comments"), ResultsModel::ColComments);
    copyMenu->addSeparator();
    copyMenu->addAction(AppIcons::results(), tr("Copy &All Details"), this, &MainWindow::onCopyAll);

    auto *toolsMenu = menu.addMenu(AppIcons::tools(), tr("&Tools"));
    toolsMenu->addAction(AppIcons::ping(), tr("&Live Ping..."), this, &MainWindow::onLivePing);
    toolsMenu->addAction(AppIcons::ping(), tr("Ping &Log..."), this, &MainWindow::onPingLog);
    toolsMenu->addAction(AppIcons::traceroute(), tr("Live &Traceroute..."), this, &MainWindow::onLiveTraceroute);
    if (!host.mac.isEmpty())
        toolsMenu->addAction(AppIcons::wakeOnLan(), tr("&Wake-on-LAN"), this, &MainWindow::onWakeOnLan);
    if (supportsRemoteShutdown(host))
        toolsMenu->addAction(AppIcons::shutdown(), tr("Remote &Shutdown / Restart..."), this, &MainWindow::onRemoteShutdown);

    // Web & shares (only for services actually detected on this host)
    menu.addSeparator();
    if (!host.shares.isEmpty() || host.hasService(445) || host.hasService(139))
        menu.addAction(AppIcons::sharedFolder(), tr("Explore Shared &Folders"), this, &MainWindow::onExploreShares);
    if (httpPort(host))
        menu.addAction(AppIcons::http(), tr("Open &HTTP"), this, &MainWindow::onOpenHttp);
    if (httpsPort(host))
        menu.addAction(AppIcons::https(), tr("Open &HTTPS"), this, &MainWindow::onOpenHttps);
    if (host.hasService(21))
        menu.addAction(AppIcons::ftp(), tr("Open &FTP"), this, &MainWindow::onOpenFtp);

    // Remote access
    menu.addSeparator();
    if (host.hasService(3389))
        menu.addAction(AppIcons::rdp(), tr("Remote &Desktop (RDP)"), this, &MainWindow::onLaunchRdp);
    if (host.hasService(22))
        menu.addAction(AppIcons::ssh(), tr("&SSH (Terminal)"), this, &MainWindow::onLaunchSsh);
    if (host.hasService(23))
        menu.addAction(AppIcons::telnet(), tr("&Telnet"), this, &MainWindow::onLaunchTelnet);
    if (host.hasService(5900))
        menu.addAction(AppIcons::vnc(), tr("&VNC"), this, &MainWindow::onLaunchVnc);

    menu.addSeparator();

    // Favorites & Comments
    if (CommentStore::instance().isFavorite(host.ip))
        menu.addAction(AppIcons::starOff(), tr("Remove from Favorites"), this, &MainWindow::onRemoveFavorite);
    else
        menu.addAction(AppIcons::star(), tr("Add to Favorites"), this, &MainWindow::onAddFavorite);

    menu.addAction(AppIcons::comment(), tr("Edit Comment..."), this, &MainWindow::onEditComment);

    menu.exec(popupPos);
}

void MainWindow::onAddFavorite()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0) {
        CommentStore::instance().saveFavoriteHost(host);
        populateFavoritesTab();
    }
}

void MainWindow::onRemoveFavorite()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0) {
        CommentStore::instance().removeFavoriteHost(host.ip);
        populateFavoritesTab();
    }
}

void MainWindow::onEditComment()
{
    QModelIndex srcIdx;
    HostInfo host = selectedHost(&srcIdx);
    if (host.ip == 0)
        return;

    QString oldComment = host.comment;
    if (oldComment.isEmpty())
        oldComment = CommentStore::instance().getComment(host.ipString());
    if (oldComment.isEmpty() && !host.mac.isEmpty())
        oldComment = CommentStore::instance().getComment(host.mac);

    bool ok = false;
    const QString comment = QInputDialog::getText(
        this,
        tr("Edit Comment"),
        tr("Comment for %1 (%2):").arg(host.displayName(), host.ipString()),
        QLineEdit::Normal,
        oldComment,
        &ok
    );

    if (ok) {
        const QString safeComment = sanitizeNetworkText(comment, 512);
        CommentStore::instance().setComment(host.ipString(), safeComment, false);
        if (!host.mac.isEmpty() && !CommentStore::instance().getComment(host.mac).isEmpty())
            CommentStore::instance().setComment(host.mac, safeComment, false);

        if (m_resultsModel->updateHostComment(host.ip, safeComment) && m_options.persistScanResults)
            CommentStore::instance().setCachedHosts(m_resultsModel->allHosts());

        m_favoritesModel->updateHostComment(host.ip, safeComment);
        if (CommentStore::instance().isFavorite(host.ip)) {
            host.comment = safeComment;
            CommentStore::instance().saveFavoriteHost(host, false);
        }
        CommentStore::instance().save();
    }
}

void MainWindow::onCopyIp()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0)
        QApplication::clipboard()->setText(host.ipString());
}

void MainWindow::onCopyMac()
{
    const HostInfo host = selectedHost();
    if (!host.mac.isEmpty())
        QApplication::clipboard()->setText(host.mac);
}

void MainWindow::onCopyAll()
{
    const HostInfo h = selectedHost();
    if (h.ip == 0)
        return;

    const QString statusStr = h.isLocalMachine
        ? tr("Local")
        : (h.status == HostStatus::Alive
            ? (h.rttMs >= 0 ? QStringLiteral("%1 (%2 ms)").arg(tr("Alive")).arg(h.rttMs) : tr("Alive"))
            : tr("Dead"));

    QString s = tr("IP: %1\nName: %2\nStatus: %3\nMAC: %4\nVendor: %5\nUser: %6\nWorkgroup: %7\n")
        .arg(h.ipString(), h.displayName(), statusStr, h.mac, h.vendor, h.netbiosUser, h.workgroup);

    if (!h.ipv6.isEmpty())
        s += QStringLiteral("IPv6: %1\n").arg(h.ipv6);

    QString comment = h.comment;
    if (comment.isEmpty())
        comment = CommentStore::instance().getComment(h.ipString());
    if (comment.isEmpty() && !h.mac.isEmpty())
        comment = CommentStore::instance().getComment(h.mac);
    if (!comment.isEmpty())
        s += tr("Comment: %1\n").arg(comment);

    if (!h.services.isEmpty()) {
        s += tr("Services:\n");
        for (const ServiceInfo &svc : h.services)
            s += QStringLiteral("  - %1 (%2): %3\n").arg(svc.name).arg(svc.port).arg(svc.detail);
    }
    if (!h.shares.isEmpty()) {
        s += tr("Shares:\n");
        for (const ShareInfo &sh : h.shares)
            s += QStringLiteral("  - %1%2\n").arg(sh.name, sh.printer ? tr(" (Printer)") : QString());
    }
    QApplication::clipboard()->setText(s);
}

void MainWindow::onExploreShares()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0)
        Launcher::exploreShares(host.ip);
}

void MainWindow::onOpenHttp()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0)
        Launcher::openHttp(host.ip, httpPort(host) ? httpPort(host) : 80);
}

void MainWindow::onOpenHttps()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0)
        Launcher::openHttps(host.ip, httpsPort(host) ? httpsPort(host) : 443);
}

void MainWindow::onOpenFtp()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0)
        Launcher::openFtp(host.ip);
}

void MainWindow::onLaunchRdp()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchRdp(host.ip))
        QMessageBox::warning(this, tr("Remote Desktop (RDP)"), tr("No compatible RDP client was found on this system."));
}

void MainWindow::onLaunchSsh()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchSsh(host.ip, 22, host.netbiosUser))
        QMessageBox::warning(this, tr("SSH"), tr("No compatible SSH client or terminal was found on this system."));
}

void MainWindow::onLaunchTelnet()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchTelnet(host.ip))
        QMessageBox::warning(this, tr("Telnet"), tr("No compatible Telnet client or terminal was found on this system."));
}

void MainWindow::onLaunchVnc()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchVnc(host.ip))
        QMessageBox::warning(this, tr("VNC"), tr("No compatible VNC viewer was found on this system."));
}

void MainWindow::onLivePing()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchPingTerminal(host.ip))
        QMessageBox::warning(this, tr("Ping"), tr("Could not open a terminal window."));
}

void MainWindow::onPingLog()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchPingLogTerminal(host.ip, host.hostName))
        QMessageBox::warning(this, tr("Ping Log"), tr("Could not open a terminal window."));
}

void MainWindow::onLiveTraceroute()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0 && !Launcher::launchTracerouteTerminal(host.ip))
        QMessageBox::warning(this, tr("Traceroute"), tr("Could not open a terminal window."));
}

void MainWindow::onWakeOnLan()
{
    const HostInfo host = selectedHost();
    if (host.mac.isEmpty()) {
        QMessageBox::warning(this, tr("Wake-on-LAN"), tr("Cannot send Wake-on-LAN packet: MAC address for %1 is unknown.").arg(host.ipString()));
        return;
    }

    if (WakeOnLan::sendMagicPacket(host.mac)) {
        m_statusLabel->setText(tr("Wake-on-LAN magic packet sent to %1 (%2)").arg(host.mac, host.ipString()));
    } else {
        QMessageBox::warning(this, tr("Wake-on-LAN"), tr("Failed to send magic packet."));
    }
}

void MainWindow::onRemoteShutdown()
{
    const HostInfo host = selectedHost();
    if (host.ip != 0) {
        ShutdownDialog dlg(host.ip, host.displayName(), this);
        dlg.exec();
    }
}
