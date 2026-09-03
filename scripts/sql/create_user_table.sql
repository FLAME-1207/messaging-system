-- 用户服务全新环境初始化：与 common/odb/include/im/user/user.hxx 的 ODB 映射保持一致。
-- 本脚本不选择或创建数据库；请显式连接到确认过的目标数据库后执行。
-- 只创建缺失表，不删除或覆盖已有用户数据；已有旧表升级请使用独立迁移脚本。
CREATE TABLE IF NOT EXISTS `user` (
    `id` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `version` BIGINT UNSIGNED NOT NULL,
    `user_id` VARCHAR(64) NOT NULL,
    `nickname` VARCHAR(64) NULL,
    `description` VARCHAR(64) NULL,
    `password` VARCHAR(255) NULL,
    `phone` VARCHAR(64) NULL,
    `avatar_id` VARCHAR(64) NULL,
    PRIMARY KEY (`id`),
    UNIQUE KEY `user_id_i` (`user_id`),
    UNIQUE KEY `nickname_i` (`nickname`),
    UNIQUE KEY `phone_i` (`phone`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
