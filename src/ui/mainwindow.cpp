// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/mainwindow.h"

#include "ui/profiledialog.h"
#include "ui/stateutils.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KNotification>
#include <KSharedConfig>
#include <KStatusNotifierItem>

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QTextCursor>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWhatsThis>

namespace kstm::ui {

namespace {

QString profileSummary(const Profile& profile)
{
    QString target = profile.host;
    if (!profile.user.isEmpty()) {
        target = profile.user + QLatin1Char('@') + target;
    }
    if (profile.port > 0) {
        target += QLatin1Char(':') + QString::number(profile.port);
    }
    return i18n("SSH target: %1", target);
}

QIcon themeIcon(const QString& name, QStyle::StandardPixmap fallback, QWidget* widget)
{
    return QIcon::fromTheme(name, widget->style()->standardIcon(fallback));
}

// KConfig 6.33 introduced syncNow() and deprecated sync(). Keep using sync()
// so binaries built against newer KConfig remain compatible with KConfig 6.31.
void syncConfigGroup(KConfigGroup& group)
{
    QT_WARNING_PUSH
    QT_WARNING_DISABLE_DEPRECATED
    group.sync();
    QT_WARNING_POP
}

} // namespace

MainWindow::MainWindow(ProfileManager* manager, QWidget* parent)
    : QMainWindow(parent), m_manager(manager), m_autostart(AutostartManager::defaultFilePath())
{
    setWindowTitle(i18n("Modern KSTM"));
    setWindowIcon(appIcon());
    resize(1040, 720);

    const KSharedConfigPtr config = KSharedConfig::openConfig();
    const KConfigGroup general(config, QStringLiteral("General"));
    m_closeToTray = general.readEntry(QStringLiteral("CloseToTray"), true);
    m_showNotifications = general.readEntry(QStringLiteral("ShowNotifications"), true);
    if (general.hasKey(QStringLiteral("Geometry"))) {
        restoreGeometry(general.readEntry(QStringLiteral("Geometry"), QByteArray()));
    }

    buildActions();
    buildMenus();
    buildCentralWidget();
    buildTray();

    connect(m_manager, &ProfileManager::profilesChanged, this, &MainWindow::refreshProfiles);
    connect(m_manager, &ProfileManager::stateChanged, this, &MainWindow::onStateChanged);
    connect(m_manager, &ProfileManager::logReceived, this, &MainWindow::onLogReceived);
    connect(m_manager, &ProfileManager::failure, this, &MainWindow::onFailure);

    {
        const QSignalBlocker closeBlocker(m_closeToTrayAction);
        const QSignalBlocker notificationBlocker(m_notificationsAction);
        const QSignalBlocker autostartBlocker(m_autostartAction);
        m_closeToTrayAction->setChecked(m_closeToTray);
        m_notificationsAction->setChecked(m_showNotifications);
        m_autostartAction->setChecked(m_autostart.isEnabled());
    }

    refreshProfiles();
}

MainWindow::~MainWindow() = default;

void MainWindow::buildActions()
{
    m_newAction =
        new QAction(themeIcon(QStringLiteral("list-add"), QStyle::SP_FileDialogNewFolder, this),
                    i18n("New Profile..."), this);
    m_newAction->setShortcut(QKeySequence::New);
    connect(m_newAction, &QAction::triggered, this, &MainWindow::newProfile);

    m_editAction = new QAction(
        themeIcon(QStringLiteral("document-edit"), QStyle::SP_FileDialogDetailedView, this),
        i18n("Edit Profile..."), this);
    m_editAction->setShortcut(QKeySequence(Qt::Key_F2));
    connect(m_editAction, &QAction::triggered, this, &MainWindow::editProfile);

    m_deleteAction =
        new QAction(themeIcon(QStringLiteral("edit-delete"), QStyle::SP_TrashIcon, this),
                    i18n("Delete Profile"), this);
    m_deleteAction->setShortcut(QKeySequence::Delete);
    connect(m_deleteAction, &QAction::triggered, this, &MainWindow::deleteProfile);

    m_connectAction =
        new QAction(themeIcon(QStringLiteral("network-connect"), QStyle::SP_MediaPlay, this),
                    i18n("Connect"), this);
    m_connectAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return));
    connect(m_connectAction, &QAction::triggered, this, &MainWindow::toggleConnection);

    m_importAction =
        new QAction(themeIcon(QStringLiteral("document-import"), QStyle::SP_DialogOpenButton, this),
                    i18n("Import legacy configuration..."), this);
    connect(m_importAction, &QAction::triggered, this, &MainWindow::importFiles);

    m_importDirAction =
        new QAction(themeIcon(QStringLiteral("document-import"), QStyle::SP_DirOpenIcon, this),
                    i18n("Import gSTM folder..."), this);
    connect(m_importDirAction, &QAction::triggered, this, &MainWindow::importGstmDirectory);

    m_quitAction = new QAction(
        themeIcon(QStringLiteral("application-exit"), QStyle::SP_DialogCloseButton, this),
        i18n("Quit"), this);
    m_quitAction->setShortcut(QKeySequence::Quit);
    connect(m_quitAction, &QAction::triggered, this, &MainWindow::quit);

    m_closeToTrayAction = new QAction(i18n("Keep running in system tray"), this);
    m_closeToTrayAction->setCheckable(true);
    m_closeToTrayAction->setChecked(m_closeToTray);
    connect(m_closeToTrayAction, &QAction::toggled, this, &MainWindow::setCloseToTray);

    m_notificationsAction = new QAction(i18n("Show notifications on failure"), this);
    m_notificationsAction->setCheckable(true);
    m_notificationsAction->setChecked(m_showNotifications);
    connect(m_notificationsAction, &QAction::toggled, this, &MainWindow::setShowNotifications);

    m_autostartAction = new QAction(i18n("Start Modern KSTM automatically at login"), this);
    m_autostartAction->setCheckable(true);
    connect(m_autostartAction, &QAction::toggled, this, &MainWindow::setStartAtLogin);

    m_aboutAction =
        new QAction(themeIcon(QStringLiteral("help-about"), QStyle::SP_MessageBoxInformation, this),
                    i18n("About Modern KSTM"), this);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::about);
}

void MainWindow::buildMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(i18n("&File"));
    fileMenu->addAction(m_newAction);
    fileMenu->addAction(m_importAction);
    fileMenu->addAction(m_importDirAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_quitAction);

    QMenu* profileMenu = menuBar()->addMenu(i18n("&Profile"));
    profileMenu->addAction(m_connectAction);
    profileMenu->addAction(m_editAction);
    profileMenu->addAction(m_deleteAction);

    QMenu* settingsMenu = menuBar()->addMenu(i18n("&Settings"));
    settingsMenu->addAction(m_closeToTrayAction);
    settingsMenu->addAction(m_notificationsAction);
    settingsMenu->addAction(m_autostartAction);

    QMenu* helpMenu = menuBar()->addMenu(i18n("&Help"));
    helpMenu->addAction(m_aboutAction);

    QToolBar* toolBar = addToolBar(i18n("Main Toolbar"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);
    toolBar->addAction(m_newAction);
    toolBar->addAction(m_editAction);
    toolBar->addAction(m_deleteAction);
    toolBar->addSeparator();
    toolBar->addAction(m_connectAction);
    toolBar->addSeparator();
    toolBar->addAction(m_importAction);
}

void MainWindow::buildCentralWidget()
{
    auto* splitter = new QSplitter(this);
    splitter->setChildrenCollapsible(false);

    auto* left = new QWidget(splitter);
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(8, 8, 4, 8);
    auto* profilesLabel = new QLabel(i18n("Profiles"), left);
    QFont boldFont = profilesLabel->font();
    boldFont.setBold(true);
    profilesLabel->setFont(boldFont);
    leftLayout->addWidget(profilesLabel);

    m_profileList = new QListWidget(left);
    m_profileList->setObjectName(QStringLiteral("profileList"));
    m_profileList->setIconSize(QSize(18, 18));
    m_profileList->setMinimumWidth(220);
    leftLayout->addWidget(m_profileList, 1);
    splitter->addWidget(left);

    m_stack = new QStackedWidget(splitter);
    splitter->addWidget(m_stack);

    // Empty state
    auto* emptyPage = new QWidget(m_stack);
    auto* emptyLayout = new QVBoxLayout(emptyPage);
    emptyLayout->addStretch();
    auto* emptyIcon = new QLabel(emptyPage);
    emptyIcon->setPixmap(appIcon().pixmap(72, 72));
    emptyIcon->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyIcon);
    auto* emptyTitle = new QLabel(i18n("No profiles yet"), emptyPage);
    QFont titleFont = emptyTitle->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.4);
    titleFont.setBold(true);
    emptyTitle->setFont(titleFont);
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    auto* emptyText = new QLabel(
        i18n("Create a profile or import an existing KSTM / gSTM configuration."), emptyPage);
    emptyText->setAlignment(Qt::AlignCenter);
    emptyText->setWordWrap(true);
    emptyLayout->addWidget(emptyText);
    auto* emptyButtons = new QHBoxLayout;
    emptyButtons->addStretch();
    auto* emptyNewButton = new QPushButton(i18n("New Profile..."), emptyPage);
    auto* emptyImportButton = new QPushButton(i18n("Import..."), emptyPage);
    emptyButtons->addWidget(emptyNewButton);
    emptyButtons->addWidget(emptyImportButton);
    emptyButtons->addStretch();
    emptyLayout->addLayout(emptyButtons);
    emptyLayout->addStretch();
    connect(emptyNewButton, &QPushButton::clicked, this, &MainWindow::newProfile);
    connect(emptyImportButton, &QPushButton::clicked, this, &MainWindow::importFiles);
    m_stack->addWidget(emptyPage);

    // Details page
    auto* detailsPage = new QWidget(m_stack);
    auto* detailsLayout = new QVBoxLayout(detailsPage);
    detailsLayout->setContentsMargins(8, 8, 8, 8);

    auto* headerLayout = new QHBoxLayout;
    m_titleLabel = new QLabel(detailsPage);
    m_titleLabel->setObjectName(QStringLiteral("profileTitle"));
    QFont profileTitleFont = m_titleLabel->font();
    profileTitleFont.setPointSizeF(profileTitleFont.pointSizeF() * 1.3);
    profileTitleFont.setBold(true);
    m_titleLabel->setFont(profileTitleFont);
    headerLayout->addWidget(m_titleLabel);
    headerLayout->addStretch();
    m_statusLabel = new QLabel(detailsPage);
    m_statusLabel->setObjectName(QStringLiteral("profileStatus"));
    headerLayout->addWidget(m_statusLabel);
    detailsLayout->addLayout(headerLayout);

    m_summaryLabel = new QLabel(detailsPage);
    m_summaryLabel->setObjectName(QStringLiteral("profileSummary"));
    detailsLayout->addWidget(m_summaryLabel);

    auto* commandLabel = new QLabel(i18n("SSH command:"), detailsPage);
    detailsLayout->addWidget(commandLabel);
    m_commandPreview = new QPlainTextEdit(detailsPage);
    m_commandPreview->setObjectName(QStringLiteral("commandPreview"));
    m_commandPreview->setReadOnly(true);
    m_commandPreview->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_commandPreview->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_commandPreview->setFixedHeight(58);
    detailsLayout->addWidget(m_commandPreview);

    auto* tunnelsLabel = new QLabel(i18n("Tunnels:"), detailsPage);
    detailsLayout->addWidget(tunnelsLabel);
    m_tunnelTable = new QTableWidget(detailsPage);
    m_tunnelTable->setObjectName(QStringLiteral("tunnelSummary"));
    m_tunnelTable->setColumnCount(5);
    m_tunnelTable->setHorizontalHeaderLabels(
        {i18n("Type"), i18n("Name"), i18n("Listen"), i18n("Destination"), i18n("State")});
    m_tunnelTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tunnelTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tunnelTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tunnelTable->verticalHeader()->setVisible(false);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    detailsLayout->addWidget(m_tunnelTable, 2);

    auto* logLabel = new QLabel(i18n("Log:"), detailsPage);
    detailsLayout->addWidget(logLabel);
    m_logView = new QPlainTextEdit(detailsPage);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(1000);
    m_logView->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_logView->setPlaceholderText(i18n("SSH output and errors will appear here."));
    detailsLayout->addWidget(m_logView, 2);

    m_stack->addWidget(detailsPage);
    setCentralWidget(splitter);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({240, 760});

    connect(m_profileList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0) {
            m_currentId.clear();
        } else if (QListWidgetItem* item = m_profileList->item(row)) {
            m_currentId = item->data(Qt::UserRole).toString();
        }
        refreshCurrentProfile();
    });
}

void MainWindow::buildTray()
{
    m_tray = new KStatusNotifierItem(this);
    m_tray->setStandardActionsEnabled(false);
    m_tray->setCategory(KStatusNotifierItem::Communications);
    m_tray->setStatus(KStatusNotifierItem::Active);
    m_tray->setIconByPixmap(appIcon());
    m_tray->setTitle(i18n("Modern KSTM"));
    m_tray->setToolTip(appIcon(), i18n("Modern KSTM"), i18n("SSH tunnel manager"));
    connect(m_tray, &KStatusNotifierItem::activateRequested, this,
            [this](bool, const QPoint&) { showAndRaise(); });
    connect(m_tray, &KStatusNotifierItem::secondaryActivateRequested, this,
            [this](const QPoint&) { showAndRaise(); });
    rebuildTrayMenu();
}

const Profile* MainWindow::currentProfile() const
{
    if (!m_manager || m_currentId.isEmpty()) {
        return nullptr;
    }
    return m_manager->profile(m_currentId);
}

void MainWindow::refreshProfiles()
{
    const QString previousId = m_currentId;
    {
        const QSignalBlocker blocker(m_profileList);
        m_profileList->clear();
        for (const Profile& profile : m_manager->profiles()) {
            auto* item = new QListWidgetItem(stateIcon(m_manager->state(profile.id)), profile.name,
                                             m_profileList);
            item->setData(Qt::UserRole, profile.id);
            item->setToolTip(
                i18n("%1 — %2", profile.name, stateDisplayName(m_manager->state(profile.id))));
        }

        int row = -1;
        for (int i = 0; i < m_profileList->count(); ++i) {
            if (m_profileList->item(i)->data(Qt::UserRole).toString() == previousId) {
                row = i;
                break;
            }
        }
        if (row < 0 && m_profileList->count() > 0) {
            row = 0;
        }
        m_profileList->setCurrentRow(row);
        m_currentId =
            row >= 0 ? m_profileList->item(row)->data(Qt::UserRole).toString() : QString();
    }
    refreshCurrentProfile();
    rebuildTrayMenu();
    updateTrayIcon();
}

void MainWindow::refreshCurrentProfile()
{
    const Profile* profile = currentProfile();
    if (!profile) {
        m_stack->setCurrentIndex(0);
        m_titleLabel->clear();
        m_statusLabel->clear();
        m_summaryLabel->clear();
        m_commandPreview->clear();
        m_tunnelTable->setRowCount(0);
        m_logView->clear();
        refreshActions();
        return;
    }

    m_stack->setCurrentIndex(1);
    m_titleLabel->setText(profile->name);
    m_summaryLabel->setText(profileSummary(*profile));
    m_commandPreview->setPlainText(m_manager->commandFor(profile->id).displayString());

    m_tunnelTable->setRowCount(static_cast<int>(profile->tunnels.size()));
    for (int row = 0; row < static_cast<int>(profile->tunnels.size()); ++row) {
        const Tunnel& tunnel = profile->tunnels.at(row);
        const QString listen =
            QStringLiteral("%1:%2").arg(tunnel.bindAddress).arg(tunnel.listenPort);
        const QString destination =
            tunnel.type == TunnelType::Dynamic
                ? i18n("SOCKS proxy")
                : QStringLiteral("%1:%2").arg(tunnel.remoteHost).arg(tunnel.remotePort);
        m_tunnelTable->setItem(row, 0, new QTableWidgetItem(tunnelTypeDisplayName(tunnel.type)));
        m_tunnelTable->setItem(row, 1, new QTableWidgetItem(tunnel.name));
        m_tunnelTable->setItem(row, 2, new QTableWidgetItem(listen));
        m_tunnelTable->setItem(row, 3, new QTableWidgetItem(destination));
        m_tunnelTable->setItem(
            row, 4, new QTableWidgetItem(tunnel.enabled ? i18n("Enabled") : i18n("Disabled")));
    }

    m_logView->setPlainText(m_manager->log(profile->id).join(QString()));
    m_logView->moveCursor(QTextCursor::End);
    refreshStatusUi();
}

void MainWindow::refreshStatusUi()
{
    const Profile* profile = currentProfile();
    if (!profile) {
        return;
    }
    const ConnectionState state = m_manager->state(profile->id);
    m_statusLabel->setText(stateDisplayName(state));
    m_statusLabel->setToolTip(state == ConnectionState::Error
                                  ? i18n("If a profile is active, disconnect it before editing.")
                                  : QString());
    refreshActions();
}

void MainWindow::refreshActions()
{
    const Profile* profile = currentProfile();
    const bool hasProfile = profile != nullptr;
    const ConnectionState state =
        hasProfile ? m_manager->state(profile->id) : ConnectionState::Disconnected;
    const bool busy = state == ConnectionState::Connecting || state == ConnectionState::Connected ||
                      state == ConnectionState::Restarting || state == ConnectionState::Stopping;

    m_editAction->setEnabled(hasProfile && !busy);
    m_deleteAction->setEnabled(hasProfile && !busy);

    if (!hasProfile) {
        m_connectAction->setEnabled(false);
        m_connectAction->setText(i18n("Connect"));
        return;
    }
    if (state == ConnectionState::Stopping) {
        m_connectAction->setEnabled(false);
        m_connectAction->setText(i18n("Stopping..."));
    } else if (busy) {
        m_connectAction->setEnabled(true);
        m_connectAction->setText(i18n("Disconnect"));
        m_connectAction->setIcon(
            themeIcon(QStringLiteral("network-disconnect"), QStyle::SP_MediaStop, this));
    } else {
        m_connectAction->setEnabled(true);
        m_connectAction->setText(i18n("Connect"));
        m_connectAction->setIcon(
            themeIcon(QStringLiteral("network-connect"), QStyle::SP_MediaPlay, this));
    }
    Q_UNUSED(state);
}

void MainWindow::rebuildTrayMenu()
{
    if (!m_tray) {
        return;
    }
    QMenu* menu = m_tray->contextMenu();
    menu->clear();

    QAction* showAction = menu->addAction(appIcon(), i18n("Show Modern KSTM"));
    connect(showAction, &QAction::triggered, this, &MainWindow::showAndRaise);

    if (!m_manager->profiles().isEmpty()) {
        menu->addSeparator();
        for (const Profile& profile : m_manager->profiles()) {
            const ConnectionState state = m_manager->state(profile.id);
            QAction* action = menu->addAction(
                stateIcon(state), i18n("%1 — %2", profile.name, stateDisplayName(state)));
            const QString id = profile.id;
            connect(action, &QAction::triggered, this, [this, id]() { toggleProfile(id); });
            action->setEnabled(state != ConnectionState::Stopping);
        }
    }

    menu->addSeparator();
    QAction* quitAction = menu->addAction(
        themeIcon(QStringLiteral("application-exit"), QStyle::SP_DialogCloseButton, this),
        i18n("Quit"));
    connect(quitAction, &QAction::triggered, this, &MainWindow::quit);
}

void MainWindow::updateTrayIcon()
{
    if (!m_tray) {
        return;
    }
    int active = 0;
    for (const Profile& profile : m_manager->profiles()) {
        const ConnectionState state = m_manager->state(profile.id);
        if (state == ConnectionState::Connected || state == ConnectionState::Connecting ||
            state == ConnectionState::Restarting) {
            ++active;
        }
    }
    const int total = static_cast<int>(m_manager->profiles().size());
    m_tray->setToolTip(appIcon(), i18n("Modern KSTM"),
                       i18n("%1 of %2 profiles active", active, total));
}

void MainWindow::selectProfile(const QString& id)
{
    for (int row = 0; row < m_profileList->count(); ++row) {
        if (m_profileList->item(row)->data(Qt::UserRole).toString() == id) {
            const QSignalBlocker blocker(m_profileList);
            m_profileList->setCurrentRow(row);
            m_currentId = id;
            refreshCurrentProfile();
            return;
        }
    }
}

bool MainWindow::selectProfileByName(const QString& name)
{
    const QString trimmed = name.trimmed();
    for (const Profile& profile : m_manager->profiles()) {
        if (profile.id == trimmed ||
            profile.name.trimmed().compare(trimmed, Qt::CaseInsensitive) == 0) {
            selectProfile(profile.id);
            return true;
        }
    }
    return false;
}

void MainWindow::newProfile()
{
    QStringList existingNames;
    for (const Profile& profile : m_manager->profiles()) {
        existingNames.append(profile.name);
    }
    ProfileDialog dialog(existingNames, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    Profile profile = dialog.profile();
    QString error;
    if (!m_manager->addProfile(profile, &error)) {
        showError(i18n("Could not create profile"), error);
        return;
    }
    selectProfile(profile.id);
}

void MainWindow::editProfile()
{
    const Profile* profile = currentProfile();
    if (!profile) {
        return;
    }
    QStringList existingNames;
    for (const Profile& other : m_manager->profiles()) {
        if (other.id != profile->id) {
            existingNames.append(other.name);
        }
    }
    ProfileDialog dialog(existingNames, this);
    dialog.setProfile(*profile);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const Profile updated = dialog.profile();
    QString error;
    if (!m_manager->updateProfile(updated, &error)) {
        showError(i18n("Could not update profile"), error);
        return;
    }
    selectProfile(updated.id);
}

void MainWindow::deleteProfile()
{
    const Profile* profile = currentProfile();
    if (!profile) {
        return;
    }
    const QString name = profile->name;
    const QString id = profile->id;
    if (QMessageBox::question(this, i18n("Delete profile"),
                              i18n("Delete the profile \"%1\"? This cannot be undone.", name),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    QString error;
    m_currentId.clear();
    if (!m_manager->removeProfile(id, &error)) {
        showError(i18n("Could not delete profile"), error);
    }
}

void MainWindow::toggleConnection()
{
    const Profile* profile = currentProfile();
    if (!profile) {
        return;
    }
    const QString id = profile->id;
    const ConnectionState state = m_manager->state(id);
    if (state == ConnectionState::Disconnected || state == ConnectionState::Error) {
        connectProfile(id);
    } else if (state == ConnectionState::Connecting || state == ConnectionState::Connected ||
               state == ConnectionState::Restarting) {
        disconnectProfile(id);
    }
}

void MainWindow::connectProfile(const QString& id)
{
    QString error;
    if (!m_manager->connectProfile(id, &error)) {
        showError(i18n("Could not connect"), error);
    }
}

void MainWindow::disconnectProfile(const QString& id)
{
    m_manager->disconnectProfile(id);
}

void MainWindow::toggleProfile(const QString& id)
{
    const ConnectionState state = m_manager->state(id);
    if (state == ConnectionState::Disconnected || state == ConnectionState::Error) {
        connectProfile(id);
    } else if (state == ConnectionState::Connecting || state == ConnectionState::Connected ||
               state == ConnectionState::Restarting) {
        disconnectProfile(id);
    }
}

void MainWindow::importFiles()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, i18n("Import legacy configuration"), QDir::homePath(),
        i18n("KSTM/gSTM configuration (*.xml *.gstm);;All files (*)"));
    if (files.isEmpty()) {
        return;
    }
    ImportResult total;
    for (const QString& file : files) {
        const ImportResult result = LegacyImporter::fromFile(file);
        total.profiles.append(result.profiles);
        total.errors.append(result.errors);
    }
    handleImportResult(total);
}

void MainWindow::importGstmDirectory()
{
    QString start = QDir::homePath() + QStringLiteral("/.config/gSTM");
    if (!QDir(start).exists()) {
        start = QDir::homePath();
    }
    const QString directory =
        QFileDialog::getExistingDirectory(this, i18n("Import gSTM folder"), start);
    if (directory.isEmpty()) {
        return;
    }
    handleImportResult(LegacyImporter::fromGstmDirectory(directory));
}

void MainWindow::handleImportResult(const ImportResult& result)
{
    QStringList errors = result.errors;
    if (!result.profiles.isEmpty()) {
        QString error;
        if (!m_manager->importProfiles(result.profiles, &error)) {
            errors.append(error);
        } else {
            QMessageBox::information(this, i18n("Import complete"),
                                     i18n("Imported %1 profile(s).", result.profiles.size()));
        }
    }
    if (!errors.isEmpty()) {
        showError(i18n("Import problems"), errors.join(QLatin1Char('\n')));
    }
}

void MainWindow::onStateChanged(const QString& id, ConnectionState state)
{
    for (int row = 0; row < m_profileList->count(); ++row) {
        QListWidgetItem* item = m_profileList->item(row);
        if (item->data(Qt::UserRole).toString() == id) {
            item->setIcon(stateIcon(state));
            if (const Profile* profile = m_manager->profile(id)) {
                item->setToolTip(i18n("%1 — %2", profile->name, stateDisplayName(state)));
            }
            break;
        }
    }
    if (id == m_currentId) {
        refreshStatusUi();
    }
    rebuildTrayMenu();
    updateTrayIcon();
}

void MainWindow::onLogReceived(const QString& id, const QString& text)
{
    if (id != m_currentId) {
        return;
    }
    m_logView->moveCursor(QTextCursor::End);
    m_logView->insertPlainText(text);
    m_logView->ensureCursorVisible();
}

void MainWindow::onFailure(const QString& id, const QString& message)
{
    const Profile* profile = m_manager->profile(id);
    if (!profile) {
        return;
    }
    statusBar()->showMessage(i18n("Connection failed: %1").arg(profile->name), 10000);
    notifyFailure(*profile, message);
}

void MainWindow::notifyFailure(const Profile& profile, const QString& message)
{
    if (!m_showNotifications) {
        return;
    }
    KNotification::event(QStringLiteral("connectionFailed"),
                         i18n("SSH tunnel failed: %1", profile.name), message, QPixmap(),
                         KNotification::CloseOnTimeout, QStringLiteral("kstm"));
}

void MainWindow::applyCliCommand(const QString& connectName, const QString& disconnectName,
                                 bool minimized)
{
    if (!connectName.isEmpty()) {
        if (selectProfileByName(connectName)) {
            connectProfile(m_currentId);
        } else {
            qWarning("Profile not found: %s", qPrintable(connectName));
        }
    }
    if (!disconnectName.isEmpty()) {
        if (selectProfileByName(disconnectName)) {
            disconnectProfile(m_currentId);
        } else {
            qWarning("Profile not found: %s", qPrintable(disconnectName));
        }
    }
    if (!minimized) {
        showAndRaise();
    }
}

void MainWindow::showAndRaise()
{
    if (isMinimized()) {
        showNormal();
    } else {
        show();
    }
    raise();
    activateWindow();
}

void MainWindow::setCloseToTray(bool enabled)
{
    m_closeToTray = enabled;
    KConfigGroup general(KSharedConfig::openConfig(), QStringLiteral("General"));
    general.writeEntry(QStringLiteral("CloseToTray"), enabled);
    syncConfigGroup(general);
}

void MainWindow::setShowNotifications(bool enabled)
{
    m_showNotifications = enabled;
    KConfigGroup general(KSharedConfig::openConfig(), QStringLiteral("General"));
    general.writeEntry(QStringLiteral("ShowNotifications"), enabled);
    syncConfigGroup(general);
}

void MainWindow::setStartAtLogin(bool enabled)
{
    QString error;
    if (!m_autostart.setEnabled(enabled, &error)) {
        const QSignalBlocker blocker(m_autostartAction);
        m_autostartAction->setChecked(m_autostart.isEnabled());
        showError(i18n("Could not update autostart"), error);
    }
}

void MainWindow::about()
{
    QMessageBox::about(
        this, i18n("About Modern KSTM"),
        i18n("<h3>Modern KSTM %1</h3>"
             "<p>KDE SSH tunnel manager, a modern rewrite inspired by KSTM and gSTM.</p>"
             "<p>Licensed under the GNU General Public License v3.0 or later.</p>"
             "<p>Copyright 2026 Modern KSTM contributors.<br>"
             "Original KSTM by Adrià Julià i Juanola.</p>")
            .arg(QCoreApplication::applicationVersion()));
}

void MainWindow::quit()
{
    m_quitting = true;
    saveGeometrySettings();
    m_manager->shutdown();
    QApplication::quit();
}

void MainWindow::saveGeometrySettings()
{
    KConfigGroup general(KSharedConfig::openConfig(), QStringLiteral("General"));
    general.writeEntry(QStringLiteral("Geometry"), saveGeometry());
    syncConfigGroup(general);
}

void MainWindow::showError(const QString& title, const QString& message)
{
    QMessageBox::warning(this, title, message);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    saveGeometrySettings();
    if (!m_quitting && m_closeToTray) {
        hide();
        event->ignore();
        return;
    }
    event->accept();
}

} // namespace kstm::ui
