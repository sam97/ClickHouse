-- Tags: distributed

-- Trino `date_trunc('week', x)` and the LogsQL `week` buckets start weeks on Monday regardless of
-- `week_functions_starting_day`. When the session's weeks start on Monday anyway, they are the native `dateTrunc` and
-- `toStartOfInterval`, also in the query sent to remote servers, so servers that don't know the internal functions with
-- weeks from Monday can run it. With weeks from another day, the remote servers get the internal functions.

SET session_timezone = 'UTC';
SET prefer_localhost_replica = 0;

DROP TABLE IF EXISTS t_week_local;
DROP TABLE IF EXISTS t_week_dist;
CREATE TABLE t_week_local (`_time` DateTime, `_msg` String) ENGINE = Memory;
CREATE TABLE t_week_dist AS t_week_local ENGINE = Distributed(test_cluster_two_shards, currentDatabase(), t_week_local);
-- Sunday 2024-01-07 is in the week of Monday 2024-01-01.
INSERT INTO t_week_local VALUES ('2024-01-07 12:00:00', 'sunday');

SET enable_trino_dialect = 1;
SET enable_logsql_dialect = 1;
SET logsql_table = 't_week_dist';

SET log_comment = '05998_trino_auto';
SET dialect = 'trino';
SELECT date_trunc('week', "_time"), count(*) FROM t_week_dist GROUP BY date_trunc('week', "_time");
SET dialect = 'clickhouse';

SET log_comment = '05998_trino_sunday';
SET week_functions_starting_day = 'sunday';
SET dialect = 'trino';
SELECT date_trunc('week', "_time"), count(*) FROM t_week_dist GROUP BY date_trunc('week', "_time");
SET dialect = 'clickhouse';
SET week_functions_starting_day = 'auto';

SET log_comment = '05998_logsql_auto';
SET dialect = 'logsql';
* | stats by (_time:week) count();
SET dialect = 'clickhouse';

SET log_comment = '05998_logsql_sunday';
SET week_functions_starting_day = 'sunday';
SET dialect = 'logsql';
* | stats by (_time:week) count();
SET dialect = 'clickhouse';
SET week_functions_starting_day = 'auto';

SET log_comment = '';
SYSTEM FLUSH LOGS query_log;

-- The functions called in the queries that the shards ran. The column names keep the text of the original calls, so only
-- the calls on the column are searched for.
SELECT
    log_comment,
    max(position(query, '__dateTruncISOWeek(\'week\', `__table1`') > 0) AS iso_date_trunc,
    max(position(query, 'dateTrunc(\'week\', `__table1`') > 0) AS date_trunc,
    max(position(query, '__toStartOfIntervalISOWeek(`__table1`') > 0) AS iso_to_start_of_interval,
    max(position(query, 'toStartOfInterval(`__table1`') > 0) AS to_start_of_interval
FROM system.query_log
WHERE event_date >= yesterday() AND NOT is_initial_query AND type = 'QueryFinish' AND log_comment LIKE '05998\_%'
    AND position(query, concat('`', currentDatabase(), '`.`t_week_local`')) > 0
GROUP BY log_comment
ORDER BY log_comment;

DROP TABLE t_week_dist;
DROP TABLE t_week_local;
