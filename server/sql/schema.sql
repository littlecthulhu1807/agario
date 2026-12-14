-- Agar.ui clone: database schema.
-- Idempotent: safe to run more than once (nothing is dropped or overwritten)

CREATE DATABASE IF NOT EXISTS agario CHARACTER SET = utf8mb4 COLLATE utf8mb4_0900_ai_ci;

USE agario;

CREATE TABLE IF NOT EXISTS accounts (
    id INT UNSIGNED NOT NULL AUTO_INCREMENT,
    username VARCHAR(16) NOT NULL,
    password_hash VARCHAR(255) NOT NULL,
    created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    last_login_at TIMESTAMP NULL DEFAULT NULL,
    PRIMARY KEY (id),
    UNIQUE KEY uq_accounts_username (username)
) ENGINE = InnoDB;

CREATE TABLE IF NOT EXISTS scores (
    id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    account_id INT UNSIGNED NOT NULL,
    peak_mass INT UNSIGNED NOT NULL,
    kills SMALLINT UNSIGNED NOT NULL DEFAULT 0,
    survival_seconds INT UNSIGNED NOT NULL,
    end_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    KEY idx_scores_account_peak (account_id, peak_mass DESC),
    CONSTRAINT fk_scores_account FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE = InnoDB;