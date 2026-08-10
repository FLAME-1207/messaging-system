-- B1 密码存储迁移：为算法、迭代次数、随机盐和摘要预留空间。
-- 执行前应确认目标数据库，并备份仍保存明文密码的旧数据。
ALTER TABLE `user`
    MODIFY COLUMN `password` VARCHAR(255) NULL;
