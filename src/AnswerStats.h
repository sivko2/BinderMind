#pragma once

#include <QString>

// Tokens and time of a question and its answer
struct AnswerStats
{
    // Tokens the model has to read: instructions, passages, earlier conversation and question; 0 while not known
    int requestTokens = 0;
    // Tokens the model has written so far
    int responseTokens = 0;
    // Time since the question was asked, in milliseconds
    qint64 elapsed = 0;
    // Time from the question to the first written token, in milliseconds
    qint64 firstToken = 0;
    // Time from the question to the last written token, in milliseconds
    qint64 lastToken = 0;

    /*
     * Takes over the tokens counted by the model.
     *
     * Parameters:
     * - request: Tokens the model has to read.
     * - response: Tokens the model has written so far.
     * - time: Time since the question was asked, in milliseconds.
     */
    void count(int request, int response, qint64 time);

    /*
     * Returns: Writing speed in tokens per second, 0 while not known.
     */
    double speed() const;

    /*
     * Returns: Tokens, time and speed for the user. Only the time while the tokens are not known.
     */
    QString text() const;
};
