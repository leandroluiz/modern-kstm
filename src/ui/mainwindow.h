// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/autostart.h"
#include "config/legacyimporter.h"
#include "domain/connectionstate.h"
#include "ssh/profilemanager.h"

#include <QMainWindow>

class KStatusNotifierItem;
class QAction;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QStackedWidget;
class QTableWidget;

namespace kstm::ui {

class MainWindow : public QMainWindow
{
    Q_OBJECT
  public:
    explicit MainWindow(ProfileManager* manager, QWidget* parent = nullptr);
    ~MainWindow() override;

    void applyCliCommand(const QString& connectName, const QString& disconnectName, bool minimized);
    void showAndRaise();

  protected:
    void closeEvent(QCloseEvent* event) override;

  private:
    void buildActions();
    void buildMenus();
    void buildCentralWidget();
    void buildTray();

    void refreshProfiles();
    void refreshCurrentProfile();
    void refreshStatusUi();
    void refreshActions();
    void rebuildTrayMenu();
    void updateTrayIcon();

    const Profile* currentProfile() const;
    void selectProfile(const QString& id);
    bool selectProfileByName(const QString& name);

    void newProfile();
    void editProfile();
    void deleteProfile();
    void toggleConnection();
    void importFiles();
    void importGstmDirectory();
    void handleImportResult(const ImportResult& result);
    void about();
    void quit();

    void connectProfile(const QString& id);
    void disconnectProfile(const QString& id);
    void toggleProfile(const QString& id);

    void onStateChanged(const QString& id, ConnectionState state);
    void onLogReceived(const QString& id, const QString& text);
    void onFailure(const QString& id, const QString& message);

    void setCloseToTray(bool enabled);
    void setShowNotifications(bool enabled);
    void setStartAtLogin(bool enabled);
    void saveGeometrySettings();
    void showError(const QString& title, const QString& message);
    void notifyFailure(const Profile& profile, const QString& message);

    ProfileManager* m_manager = nullptr;
    AutostartManager m_autostart;
    bool m_closeToTray = true;
    bool m_showNotifications = true;
    bool m_quitting = false;
    QString m_currentId;

    QListWidget* m_profileList = nullptr;
    QStackedWidget* m_stack = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QPlainTextEdit* m_commandPreview = nullptr;
    QTableWidget* m_tunnelTable = nullptr;
    QPlainTextEdit* m_logView = nullptr;

    QAction* m_newAction = nullptr;
    QAction* m_editAction = nullptr;
    QAction* m_deleteAction = nullptr;
    QAction* m_connectAction = nullptr;
    QAction* m_importAction = nullptr;
    QAction* m_importDirAction = nullptr;
    QAction* m_quitAction = nullptr;
    QAction* m_closeToTrayAction = nullptr;
    QAction* m_notificationsAction = nullptr;
    QAction* m_autostartAction = nullptr;
    QAction* m_aboutAction = nullptr;

    KStatusNotifierItem* m_tray = nullptr;
};

} // namespace kstm::ui
