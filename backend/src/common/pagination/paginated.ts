import type { PaginationQueryDto } from './pagination-query.dto.js';

export interface Paginated<T> {
  data: T[];
  meta: { page: number; limit: number; total: number };
}

export function paginated<T>(
  data: T[],
  query: PaginationQueryDto,
  total: number,
): Paginated<T> {
  return { data, meta: { page: query.page, limit: query.limit, total } };
}
