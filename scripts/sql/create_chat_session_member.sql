CREATE TABLE IF NOT EXISTS `chat_session_member` (
    `id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `chat_session_id` VARCHAR(64) NOT NULL,
    `user_id` VARCHAR(64) NOT NULL,
    PRIMARY KEY (`id`),
    INDEX `chat_session_member_chat_session_id_i` (`chat_session_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
