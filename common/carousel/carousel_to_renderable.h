#pragma once

#include "..\renderable.h"
#include "carousel.h"

struct game_to_renderable {

	static void ct(float* dst, glm::vec3 src) {
		dst[0] = src.x;
		dst[1] = src.y;
		dst[2] = src.z;
	}

	static void to_track(const race& r, renderable& r_t) {
		const auto& left = r.t().curbs[0];
		const auto& right = r.t().curbs[1];

		std::vector<float> positions;
		std::vector<float> uvs;
		std::vector<float> normals;

		float accumulated_length = 0.0f;
		float uv_scale = 30.0f;

		for (size_t i = 0; i < left.size(); ++i) {
			glm::vec3 p0 = left[i];
			glm::vec3 p1 = right[i];

			// Posizioni
			positions.push_back(p0.x); positions.push_back(p0.y); positions.push_back(p0.z);
			positions.push_back(p1.x); positions.push_back(p1.y); positions.push_back(p1.z);

			// UV
			if (i > 0) {
				glm::vec3 prev_center = 0.5f * (left[i - 1] + right[i - 1]);
				glm::vec3 curr_center = 0.5f * (p0 + p1);
				accumulated_length += glm::length(curr_center - prev_center);
			}
			float tex_v = accumulated_length / uv_scale;

			uvs.push_back(0.0f); uvs.push_back(tex_v);
			uvs.push_back(1.0f); uvs.push_back(tex_v);

			// Normali piatte (verso l’alto)
			for (int j = 0; j < 2; ++j) {
				normals.push_back(0.0f);
				normals.push_back(1.0f);
				normals.push_back(0.0f);
			}
		}

		r_t.create();
		r_t.vn = positions.size() / 3;
		r_t.mode = GL_TRIANGLE_STRIP;

		r_t.add_vertex_attribute<float>(positions.data(), positions.size(), 0, 3);
		r_t.add_vertex_attribute<float>(uvs.data(), uvs.size(), 1, 2);
		r_t.add_vertex_attribute<float>(normals.data(), normals.size(), 2, 3);
	}

	static void to_stick_object(const std::vector<stick_object>& vec, renderable& r_t) {
		std::vector<float> buffer_pos;
		buffer_pos.resize((vec.size() * 2) * 3);
		for (unsigned int i = 0; i < vec.size(); ++i) {
			ct(&buffer_pos[(2 * i) * 3], vec[i].pos);
			ct(&buffer_pos[(2 * i + 1) * 3], vec[i].pos + glm::vec3(0, vec[i].height, 0));
		}
		r_t.add_vertex_attribute<float>(&buffer_pos[0], static_cast<unsigned int>(buffer_pos.size()), 0, 3);
	}

	static void to_tree(const race& r, renderable& r_t) {
		to_stick_object(r.trees(), r_t);
	}

	static void to_lamps(const race& r, renderable& r_t) {
		to_stick_object(r.lamps(), r_t);
	}

	static void to_heightfield(const race& r, renderable& r_hf, float tileScale = 5.0f) {
		std::vector<unsigned int> buffer_id;
		const unsigned int Z = static_cast<unsigned int>(r.ter().size_pix[1]);
		const unsigned int X = static_cast<unsigned int>(r.ter().size_pix[0]);

		terrain ter = r.ter();
		std::vector<float> hf3d;
		std::vector<float> uv;
		std::vector<glm::vec3> normals_per_vertex(X * Z, glm::vec3(0.0f));

		for (unsigned int iz = 0; iz < Z; ++iz) {
			for (unsigned int ix = 0; ix < X; ++ix) {
				float x = ter.rect_xz[0] + (ix / float(X - 1)) * ter.rect_xz[2];
				float z = ter.rect_xz[1] + (iz / float(Z - 1)) * ter.rect_xz[3];
				float y = r.ter().hf(ix, iz);

				hf3d.push_back(x);
				hf3d.push_back(y);
				hf3d.push_back(z);

				float u = ix / float(X - 1) * tileScale;
				float v = iz / float(Z - 1) * tileScale;
				uv.push_back(u);
				uv.push_back(v);
			}
		}

		for (unsigned int iz = 0; iz < Z - 1; ++iz) {
			for (unsigned int ix = 0; ix < X - 1; ++ix) {
				unsigned int i0 = iz * X + ix;
				unsigned int i1 = iz * X + (ix + 1);
				unsigned int i2 = (iz + 1) * X + (ix + 1);
				unsigned int i3 = (iz + 1) * X + ix;

				buffer_id.push_back(i0);
				buffer_id.push_back(i2);
				buffer_id.push_back(i1);

				buffer_id.push_back(i0);
				buffer_id.push_back(i3);
				buffer_id.push_back(i2);

				glm::vec3 p0(hf3d[3 * i0 + 0], hf3d[3 * i0 + 1], hf3d[3 * i0 + 2]);
				glm::vec3 p1(hf3d[3 * i2 + 0], hf3d[3 * i2 + 1], hf3d[3 * i2 + 2]);
				glm::vec3 p2(hf3d[3 * i1 + 0], hf3d[3 * i1 + 1], hf3d[3 * i1 + 2]);
				glm::vec3 n1 = glm::normalize(glm::cross(p1 - p0, p2 - p0));

				normals_per_vertex[i0] += n1;
				normals_per_vertex[i2] += n1;
				normals_per_vertex[i1] += n1;

				p0 = glm::vec3(hf3d[3 * i0 + 0], hf3d[3 * i0 + 1], hf3d[3 * i0 + 2]);
				p1 = glm::vec3(hf3d[3 * i3 + 0], hf3d[3 * i3 + 1], hf3d[3 * i3 + 2]);
				p2 = glm::vec3(hf3d[3 * i2 + 0], hf3d[3 * i2 + 1], hf3d[3 * i2 + 2]);
				glm::vec3 n2 = glm::normalize(glm::cross(p1 - p0, p2 - p0));

				normals_per_vertex[i0] += n2;
				normals_per_vertex[i3] += n2;
				normals_per_vertex[i2] += n2;
			}
		}

		std::vector<float> normals;
		for (const auto& n : normals_per_vertex) {
			glm::vec3 nn = glm::normalize(n);
			normals.push_back(nn.x);
			normals.push_back(nn.y);
			normals.push_back(nn.z);
		}

		r_hf.add_vertex_attribute<float>(&hf3d[0], static_cast<unsigned int>(hf3d.size()), 0, 3);
		r_hf.add_vertex_attribute<float>(&uv[0], static_cast<unsigned int>(uv.size()), 1, 2);
		r_hf.add_vertex_attribute<float>(&normals[0], static_cast<unsigned int>(normals.size()), 2, 3);
		r_hf.add_indices<unsigned int>(&buffer_id[0], static_cast<unsigned int>(buffer_id.size()), GL_TRIANGLES);
	}
};
