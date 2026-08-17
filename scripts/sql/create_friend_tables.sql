CREATE TABLE IF NOT EXISTS `relation` (
    `id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `user_id` VARCHAR(64) NOT NULL,
    `peer_id` VARCHAR(64) NOT NULL,
    PRIMARY KEY (`id`),
    KEY `relation_user_id_i` (`user_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `friend_apply` (
    `id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `event_id` VARCHAR(64) NOT NULL,
    `applicant_id` VARCHAR(64) NOT NULL,
    `respondent_id` VARCHAR(64) NOT NULL,
    PRIMARY KEY (`id`),
    UNIQUE KEY `friend_apply_event_id_i` (`event_id`),
    KEY `friend_apply_applicant_id_i` (`applicant_id`),
    KEY `friend_apply_respondent_id_i` (`respondent_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS `chat_session` (
    `id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `session_id` VARCHAR(64) NOT NULL,
    `session_name` VARCHAR(128) NOT NULL,
    `session_type` INT NOT NULL,
    PRIMARY KEY (`id`),
    UNIQUE KEY `chat_session_session_id_i` (`session_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
