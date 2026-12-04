// Copyright (c) 2011-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef OBSCOIN_QT_OBSCOINADDRESSVALIDATOR_H
#define OBSCOIN_QT_OBSCOINADDRESSVALIDATOR_H

#include <QValidator>

/** Base58 entry widget validator, checks for valid characters and
 * removes some whitespace.
 */
class ObscoinAddressEntryValidator : public QValidator
{
    Q_OBJECT

public:
    explicit ObscoinAddressEntryValidator(QObject *parent);

    State validate(QString &input, int &pos) const override;
};

/** Obsidian Seal Coin address widget validator, checks for a valid obscoin address.
 */
class ObscoinAddressCheckValidator : public QValidator
{
    Q_OBJECT

public:
    explicit ObscoinAddressCheckValidator(QObject *parent);

    State validate(QString &input, int &pos) const override;
};

#endif // OBSCOIN_QT_OBSCOINADDRESSVALIDATOR_H
