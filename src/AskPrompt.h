#pragma once

#include "KnowledgeBase.h"

#include <QList>
#include <QString>

// Question and answer of a conversation
struct Exchange
{
    // Question of the user
    QString question;
    // Answer of the model
    QString answer;
};

// Writes the texts a language model gets for a question
class AskPrompt
{
public:
    /*
     * Returns: Instructions for the model.
     */
    static QString instructions();

    /*
     * Puts the passages found in the knowledge in front of a question.
     *
     * Parameters:
     * - question: Question of the user.
     * - passages: Passages, the best one first.
     *
     * Returns: Text for the model.
     */
    static QString question(const QString &question, const QList<Passage> &passages);

    /*
     * Chooses the words to look for. A short question ("And in winter?") needs the words of the one before.
     *
     * Parameters:
     * - question: Question of the user.
     * - history: Earlier questions and answers.
     *
     * Returns: Text for KnowledgeBase::search.
     */
    static QString searchText(const QString &question, const QList<Exchange> &history);
};
