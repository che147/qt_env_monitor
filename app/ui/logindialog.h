#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;

// 登录对话框：区分管理员（可控制设备、修改阈值）与访客（只读查看）。
class LoginDialog : public QDialog
{
    Q_OBJECT
public:
    enum class Role { Admin, Guest };

    explicit LoginDialog(QWidget *parent = nullptr);

    QString userName() const;
    Role role() const;
    bool isAdmin() const;

    static bool validateCredentials(const QString &userName, const QString &password, Role *role);

private slots:
    void onLoginClicked();

private:
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLabel *m_errorLabel = nullptr;
    QString m_userName;
    Role m_role = Role::Guest;
};

#endif // LOGINDIALOG_H
