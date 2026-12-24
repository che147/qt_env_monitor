#include "logindialog.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("登录 - 室内环境监测与智能调节系统"));
    setModal(true);
    setMinimumWidth(420);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 26, 32, 24);
    layout->setSpacing(12);

    auto *titleLabel = new QLabel(QStringLiteral("室内环境监测与智能调节系统"), this);
    titleLabel->setObjectName(QStringLiteral("loginTitle"));
    titleLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(titleLabel);

    auto *subtitleLabel = new QLabel(QStringLiteral("《Qt 应用程序开发》课程设计 · 监控端"), this);
    subtitleLabel->setObjectName(QStringLiteral("loginSubtitle"));
    subtitleLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(subtitleLabel);

    layout->addSpacing(6);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(10);

    m_userEdit = new QLineEdit(this);
    m_userEdit->setPlaceholderText(QStringLiteral("请输入用户名"));
    m_userEdit->setText(QStringLiteral("admin"));
    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);

    form->addRow(QStringLiteral("用户名"), m_userEdit);
    form->addRow(QStringLiteral("密  码"), m_passwordEdit);
    layout->addLayout(form);

    auto *hintLabel = new QLabel(QStringLiteral("演示账号：管理员 admin / admin123；访客 guest / guest123"), this);
    hintLabel->setObjectName(QStringLiteral("hintLabel"));
    hintLabel->setWordWrap(true);
    layout->addWidget(hintLabel);

    m_errorLabel = new QLabel(this);
    m_errorLabel->setObjectName(QStringLiteral("errorLabel"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setMinimumHeight(18);
    layout->addWidget(m_errorLabel);

    auto *buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    auto *loginButton = new QPushButton(QStringLiteral("登录"), this);
    loginButton->setObjectName(QStringLiteral("primaryButton"));
    loginButton->setDefault(true);
    loginButton->setMinimumWidth(96);
    auto *cancelButton = new QPushButton(QStringLiteral("退出"), this);
    cancelButton->setMinimumWidth(96);
    buttonLayout->addWidget(loginButton);
    buttonLayout->addSpacing(8);
    buttonLayout->addWidget(cancelButton);
    layout->addSpacing(4);
    layout->addLayout(buttonLayout);

    connect(loginButton, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_userEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);

    m_passwordEdit->setFocus();
}

QString LoginDialog::userName() const
{
    return m_userName;
}

LoginDialog::Role LoginDialog::role() const
{
    return m_role;
}

bool LoginDialog::isAdmin() const
{
    return m_role == Role::Admin;
}

bool LoginDialog::validateCredentials(const QString &userName, const QString &password, Role *role)
{
    if (userName == QLatin1String("admin") && password == QLatin1String("admin123")) {
        if (role) {
            *role = Role::Admin;
        }
        return true;
    }
    if (userName == QLatin1String("guest") && password == QLatin1String("guest123")) {
        if (role) {
            *role = Role::Guest;
        }
        return true;
    }
    return false;
}

void LoginDialog::onLoginClicked()
{
    const QString user = m_userEdit->text().trimmed();
    const QString password = m_passwordEdit->text();
    if (user.isEmpty() || password.isEmpty()) {
        m_errorLabel->setText(QStringLiteral("请输入用户名和密码"));
        return;
    }
    Role role = Role::Guest;
    if (!validateCredentials(user, password, &role)) {
        m_errorLabel->setText(QStringLiteral("用户名或密码错误，请重试"));
        m_passwordEdit->clear();
        m_passwordEdit->setFocus();
        return;
    }
    m_userName = user;
    m_role = role;
    accept();
}
